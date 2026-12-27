#include "pmsm_sim.hpp"

#include <algorithm>
#include <filesystem>

// #include "hnlib/csv_writer.h"

void PmsmSim::Step(const Input& input) {
  s.v_abc_a = static_cast<double>(input.v_abc.a);
  s.v_abc_b = static_cast<double>(input.v_abc.b);
  s.v_abc_c = static_cast<double>(input.v_abc.c);

  s.torque_ext = static_cast<double>(input.torque_ext);

  for (int i = 0; i < kNumSubsteps; i++) {
    Substep();
  }

  s.t += (kSubstepDt * kNumSubsteps);
}

double constrain(double in, double min, double max) {
    return (in < min) ? min : (in > max) ? max : in;
}

void PmsmSim::Substep() {
  // precondition: state struct has values for time t0
  // postcondition: state struct has values for time t0 + dt

  // ===== integrate electrical dynamics =====
  double cos = std::cos(s.phase);
  double sin = std::sin(s.phase);

  // Dq transform
  constexpr double kSqrtTwoThirds =0.81649658092772603446;
  constexpr double kHalfSqrtThree = 0.86602540378443859659;
  constexpr double kHalf = 0.5;
  constexpr double kPi = 3.14159265358979311600;

  s.v_dq_d = kSqrtTwoThirds *                                      //
             ((cos)*s.v_abc_a +                                    //
              (-kHalf * cos + kHalfSqrtThree * sin) * s.v_abc_b +  //
              (-kHalf * cos - kHalfSqrtThree * sin) * s.v_abc_c);
  s.v_dq_q = kSqrtTwoThirds *                                     //
             ((-sin) * s.v_abc_a +                                //
              (kHalfSqrtThree * cos + kHalf * sin) * s.v_abc_b +  //
              (-kHalfSqrtThree * cos + kHalf * sin) * s.v_abc_c);

  const double i_dq_deriv_d =
      (s.v_dq_d - p.phase_resistance * s.i_dq_d +
       p.phase_inductance * s.phase_velocity * s.i_dq_q) /
      p.phase_inductance;
  const double i_dq_deriv_q =
      (s.v_dq_q - p.phase_resistance * s.i_dq_q -
       p.phase_inductance * s.phase_velocity * s.i_dq_d -
       p.torque_constant * s.velocity) /
      p.phase_inductance;
  s.i_dq_d = s.i_dq_d + i_dq_deriv_d * kSubstepDt;
  s.i_dq_q = s.i_dq_q + i_dq_deriv_q * kSubstepDt;

  // Inverse Dq transform
  s.i_abc_a = kSqrtTwoThirds * ((cos)*s.i_dq_d + (-sin) * s.i_dq_q);
  s.i_abc_b =
      kSqrtTwoThirds * ((-kHalf * cos + kHalfSqrtThree * sin) * s.i_dq_d +
                        (kHalfSqrtThree * cos + kHalf * sin) * s.i_dq_q);
  s.i_abc_c =
      kSqrtTwoThirds * ((-kHalf * cos - kHalfSqrtThree * sin) * s.i_dq_d +
                        (-kHalfSqrtThree * cos + kHalf * sin) * s.i_dq_q);

  const double next_torque_em = s.i_dq_q * p.torque_constant;

  // ===== integrate mechanical dynamics =====
  s.torque_net = s.torque_em - s.velocity * p.rotational_drag;
  s.torque_em = next_torque_em;

  const double acceleration =
      (s.torque_net + s.torque_ext) / p.rotational_inertia;
  const double next_velocity = s.velocity + acceleration * kSubstepDt;
  // const accel during interval (trapezoidal integration)
  const double next_position = s.position + s.velocity * kSubstepDt +
                               0.5 * acceleration * kSubstepDt * kSubstepDt;
  s.position = next_position;
  s.velocity = next_velocity;

  // ===== compute rotor, phase angles from out angle =====
  s.rotor_position = s.position * p.output_geardown;
  s.rotor_velocity = s.velocity * p.output_geardown;

  s.phase = std::fmod(
      (s.position * p.output_geardown * static_cast<double>(p.num_pole_pairs)),
      (2.0 * kPi));
  if (s.phase < 0.0) s.phase += 2.0 * kPi;
  s.phase_velocity =
      s.velocity * p.output_geardown * static_cast<double>(p.num_pole_pairs);

  // ===== compute power quantities =====
  s.mech_power = s.velocity * s.torque_net;
  s.elec_power = s.v_dq_d * s.i_dq_d + s.v_dq_q * s.i_dq_q;
  s.efficiency = (s.elec_power != 0.0)
                     ? constrain(s.mech_power / s.elec_power, 0.0, 1.0)
                     : 1.0;  // 100% eff when spinning under no power
}

// void PmsmSim::WriteCsvHeader(std::ostream& outs) {
//   outs << "t,position,velocity,torque_em,i_dq.d,i_dq.q,v_dq.d,v_dq.q\n";
// }

// std::ostream& operator<<(std::ostream& outs, const PmsmSim::State& s) {
//   return outs << s.t << ","          //
//               << s.position << ","   //
//               << s.velocity << ","   //
//               << s.torque_em << ","  //
//               << s.i_dq.d << ","     //
//               << s.i_dq.q << ","     //
//               << s.v_dq.d << ","     //
//               << s.v_dq.q << "\n";   //
// }

PmsmSimContext::PmsmSimContext() {
  // init controller
  cp.UpdateDerivedParams();

  // PID params: critically damped, no integral term
  cp.controller.k_d = 2.0f * 2.0f * kPi *
                      cp.controller.bw * m.p.rotational_inertia;
  cp.controller.k_p =
      cp.controller.k_d * cp.controller.k_d / (4.0f * m.p.rotational_inertia);
  cp.controller.k_i = 0.0f;

//   // init logging
//   std::filesystem::create_directory("sim-results/");
//   outf = std::ofstream("sim-results/" + std::string(filename));
//   // log header row
//   hnlib::serdes::CsvSchemaSerializer header_writer(outf);
//   header_writer.Serialize(*this);
}

void PmsmSimContext::Run(const double time) {
  const int num_steps =
      static_cast<int>(time * static_cast<double>(kPwmFrequency));

  // log initial state
  motor_state = m.s;
  controller_state = c.s;
//   writer.Serialize(*this);

  for (int i = 0; i < num_steps; i++) {
    // controller outputs at time t
    const float v_bus_f = static_cast<float>(v_bus);
    const Abc v_abc = {
        v_bus_f * (c.s.duty_abc.a),
        v_bus_f * (c.s.duty_abc.b),
        v_bus_f * (c.s.duty_abc.c),
    };
    // sim outputs at time t
    const Abc i_abc = {
        static_cast<float>(m.s.i_abc_a),
        static_cast<float>(m.s.i_abc_b),
        static_cast<float>(m.s.i_abc_c),
    };
    const double rotor_position = static_cast<double>(m.s.rotor_position);

    // run both sim and ctl "in parallel" (no quantity dependencies)
    m.Step(PmsmSim::Input{static_cast<float>(torque_ext), v_abc});
    input.i_abc = i_abc;
    input.rotor_position = rotor_position;
    input.v_bus_filt = static_cast<float>(v_bus);
    c.Update(input);

    // log state
    motor_state = m.s;
    controller_state = c.s;
    // writer.Serialize(*this);
  }

//   outf.close();
}