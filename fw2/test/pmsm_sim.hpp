#ifndef PMSM_SIM_HPP
#define PMSM_SIM_HPP

#include <fstream>

#include "params.hpp"
#include "foc/foc_math.hpp"
#include "foc/pmsm_controller.hpp"

struct PmsmSimState {
  double t;
 double position;
 double velocity;
 double torque_em;
 double torque_ext;
 double torque_net;
 double rotor_position;
 double rotor_velocity;
 double phase;
 double phase_velocity;
 double i_abc_a;
 double i_abc_b;
 double i_abc_c;
 double i_dq_d;
 double i_dq_q;
 double v_abc_a;
 double v_abc_b;
 double v_abc_c;
 double v_dq_d;
 double v_dq_q;
 double mech_power;
 double elec_power;
 double efficiency;
};

class PmsmSim {
 public:
  struct Input {
    float torque_ext;
    Abc v_abc;
  };
  using State = PmsmSimState;
  struct Params {
    double rotational_inertia = 1e-4;
    double rotational_drag = 1e-2;
    double output_geardown = 8.0;
    int num_pole_pairs = 14;
    double phase_resistance = 480e-3;
    double phase_inductance = 370e-6;
    double torque_constant = 0.47;
  };
  State s{};
  Params p{};

  void Step(const Input& input);
  // static void WriteCsvHeader(std::ostream& outs);
  // friend std::ostream& operator<<(std::ostream& outs, const State& s);

 private:
  void Substep();
  static constexpr int kNumSubsteps = 10;
  static constexpr double kSubstepDt = kPwmPeriod / kNumSubsteps;
};

struct PmsmSimContext {
  double v_bus = 24.0;
  double torque_ext = 0.0;
  PmsmSim m{};
  PmsmSimState motor_state;
  Params cp{};
  PmsmController::Input input{};
  PmsmController c{&cp};
  PmsmControllerState controller_state;

  // std::ofstream outf;
  // hnlib::serdes::CsvSerializer writer;

  PmsmSimContext();

  void ApplyExternalTorque(const double torque_ext_) {
    torque_ext = torque_ext_;
  }
  void ApplyCommand(const PmsmControllerMode& mode,  //
                    double arg1, double arg2, double arg3) {
    input.mode = mode;
    input.arg1 = arg1;
    input.arg2 = arg2;
    input.arg3 = arg3;
  }
  void Run(const double time);
};

#endif