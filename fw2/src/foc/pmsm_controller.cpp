#include "pmsm_controller.hpp"

#include <algorithm>

#include "params.hpp"

float clamp(float in, float min, float max) {
  return (in < min) ? min : (in > max) ? max: in;
}

void PmsmController::Update(const Input& input) {
  // ingest input into state
  s.i_abc = input.i_abc;
  s.rotor_position_input = input.rotor_position;
  s.v_bus_filt = input.v_bus_filt;
  s.mode = input.mode;
  s.arg1 = input.arg1;
  s.arg2 = input.arg2;
  s.arg3 = input.arg3;

  // ===== rotor angle observer PLL ======
  const float rotor_position_err = s.rotor_position_input - s.rotor_position;
  s.rotor_position +=
      (params->derived.pll_kp * rotor_position_err + s.rotor_velocity) *
      kPwmPeriod;
  s.rotor_velocity += params->derived.pll_ki * rotor_position_err * kPwmPeriod;

  // convert pos, vel from rotor to output shaft and electrical phase
  s.position = s.rotor_position / params->motor.output_geardown;
  s.velocity = s.rotor_velocity / params->motor.output_geardown;
  s.phase = std::fmod(s.rotor_position * params->motor.num_pole_pairs,
                      2.0f * kPi);
  if (s.phase < 0.0f) s.phase += 2.0f * kPi;
  s.phase_velocity = s.rotor_velocity * params->motor.num_pole_pairs;

  // ===== transform ADC measurements of current =====
  CosSin phase_cs = CosSin::Compute(s.phase);
  DqTransform(phase_cs, s.i_abc, s.i_dq);

  // ===== Position, Velocity, Torque controller =====
  if (s.mode == PmsmControllerMode::kPosVelTorque) {
    const float cmd_position = s.arg1;
    const float cmd_velocity = s.arg2;
    const float cmd_torque = s.arg3;

    // find position reference
    if (!std::isnan(cmd_position)) {
      // use command position if available
      s.ref_position = cmd_position;
    } else if (!std::isnan(cmd_velocity)) {
      // if ONLY command velocity is available, make a moving position reference
      if (!std::isnan(s.ref_position)) {
        s.ref_position = s.ref_position + cmd_velocity * kPwmPeriod;
      } else {
        s.ref_position = s.position;
      }
    } else {
      // no position reference
      s.ref_position = NAN;
    }

    const float position_err =
        !std::isnan(s.ref_position) ? (s.ref_position - s.position) : 0.0f;

    // position error integral
    if (!std::isnan(s.ref_position)) {
      s.position_err_integral +=
          position_err * params->controller.k_i * kPwmPeriod;
      if (!std::isnan(params->controller.integral_limit)) {
        s.position_err_integral = clamp(
            s.position_err_integral, -params->controller.integral_limit,
            +params->controller.integral_limit);
      }
    } else {
      s.position_err_integral = 0.0f;
    }

    // set Kd term to 0 when no vel ref avail
    const float velocity_err =
        !std::isnan(cmd_velocity) ? (cmd_velocity - s.velocity) : 0.0f;

    const float ff_torque = !std::isnan(cmd_torque) ? cmd_torque : 0.0f;

    // combine P, I, D, ff terms
    s.torque = params->controller.k_p * position_err + s.position_err_integral +
               params->controller.k_d * velocity_err + ff_torque;

    // use filtered velocity for diamond torque limiting
    // s.velocity_filt = s.velocity;
    // (1.0f - params->derived.velocity_filter_alpha) * s.velocity_filt +
    // params->derived.velocity_filter_alpha * s.velocity;

    // diamond torque limiting based on vel
    const float torque_limit = params->controller.torque_limit;

    const float torque_limit_upper =
        clamp(-params->controller.torque_limit_slope *
                       (s.velocity - params->controller.torque_limit_zerocross),
                   -torque_limit, torque_limit);
    const float torque_limit_lower =
        clamp(-params->controller.torque_limit_slope *
                       (s.velocity + params->controller.torque_limit_zerocross),
                   -torque_limit, torque_limit);

    s.torque_limited =
        clamp(s.torque, torque_limit_lower, torque_limit_upper);

    // s.torque_limited = clamp(s.torque, -torque_limit, +torque_limit);
    s.ref_i_dq = {
        .d = 0.0f,
        .q = s.torque_limited * params->derived.recip_torque_constant,
    };
  }
  // or bypass PosVelTorque controller
  else if (s.mode == PmsmControllerMode::kCurrentDq) {
    s.ref_i_dq = {.d = s.arg1, .q = s.arg2};
  }
  // or we are in one of the voltage control modes
  else {
    s.ref_i_dq = {.d = NAN, .q = NAN};
  }

  // ===== Field-Oriented Control =====
  // one of the current control modes
  if (!std::isnan(s.ref_i_dq.d) && !std::isnan(s.ref_i_dq.q)) {
    // i_dq reference rate limiting
    if (!std::isnan(params->controller.foc_i_dq_ref_rate_limit)) {
      const Dq ref_i_dq_delta_desired = {
          .d = s.ref_i_dq.d - s.ref_i_dq_filt.d,
          .q = s.ref_i_dq.q - s.ref_i_dq_filt.q,
      };
      s.ref_i_dq_filt = Dq{
          .d = s.ref_i_dq_filt.d +
               clamp(ref_i_dq_delta_desired.d,
                          -params->derived.i_dq_ref_delta_max,
                          +params->derived.i_dq_ref_delta_max),
          .q = s.ref_i_dq_filt.q +
               clamp(ref_i_dq_delta_desired.q,
                          -params->derived.i_dq_ref_delta_max,
                          +params->derived.i_dq_ref_delta_max),
      };
    } else {
      s.ref_i_dq_filt = s.ref_i_dq;
    }

    const Dq i_dq_err = {
        .d = s.ref_i_dq_filt.d - s.i_dq.d,
        .q = s.ref_i_dq_filt.q - s.i_dq.q,
    };
    s.i_dq_err_integral = {
        .d = s.i_dq_err_integral.d +
             i_dq_err.d * params->derived.foc_k_i * kPwmPeriod,
        .q = s.i_dq_err_integral.q +
             i_dq_err.q * params->derived.foc_k_i * kPwmPeriod,
    };
    // integral limiting
    if (!std::isnan(params->controller.foc_integral_limit)) {
      s.i_dq_err_integral = {
          .d = clamp(s.i_dq_err_integral.d,
                          -params->controller.foc_integral_limit,
                          +params->controller.foc_integral_limit),
          .q = clamp(s.i_dq_err_integral.q,
                          -params->controller.foc_integral_limit,
                          +params->controller.foc_integral_limit),

      };
    }

    // decoupling & bemf feedforward terms
    const Dq feedforward = {
        .d = (-s.i_dq.q * s.phase_velocity * params->motor.phase_inductance) *
             params->controller.foc_feedforward_frac,
        .q = ((+s.i_dq.d * s.phase_velocity * params->motor.phase_inductance) +
              (params->motor.torque_constant * s.velocity)) *
             params->controller.foc_feedforward_frac,
    };

    // combine all terms to get v_dq
    s.v_dq = {
        .d = i_dq_err.d * params->derived.foc_k_p + s.i_dq_err_integral.d +
             feedforward.d,
        .q = i_dq_err.q * params->derived.foc_k_p + s.i_dq_err_integral.q +
             feedforward.q,
    };
  }
  // not one of the current control modes, but still generates a v_dq signal
  else if (s.mode == PmsmControllerMode::kVoltageDq) {
    s.v_dq = {.d = s.arg1, .q = s.arg2};
  } else if (s.mode == PmsmControllerMode::kVoltageMagPhase) {
    const float mag = s.arg1;
    const float phase = s.arg2;
    const CosSin cs = CosSin::Compute(phase);
    s.v_dq = {
        .d = mag * cs.cos,
        .q = mag * cs.sin,
    };
  }
  // does not use v_dq
  else {
    s.v_dq = {
        .d = NAN,
        .q = NAN,
    };
  }

  // ===== Transform v_dq to phase voltages =====
  // if prev steps provided a v_dq
  if (!std::isnan(s.v_dq.d) && !std::isnan(s.v_dq.q)) {
    // limit v_dq vector magnitude to stay within rails
    const float v_dq_mag_max = s.v_bus_filt * params->controller.duty_max *
                               kHalfSqrtTwo;
    // TODO: optimize norm w/ CORDIC
    const float v_dq_mag = std::sqrt(s.v_dq.d * s.v_dq.d + s.v_dq.q * s.v_dq.q);
    float v_dq_rescale;
    bool v_dq_limited;
    if (v_dq_mag > v_dq_mag_max) {
      v_dq_rescale = (v_dq_mag_max / v_dq_mag);
      v_dq_limited = true;
    } else {
      v_dq_rescale = 1.0f;
      v_dq_limited = false;
    }

    s.v_dq_limited = {
        .d = s.v_dq.d * v_dq_rescale,
        .q = s.v_dq.q * v_dq_rescale,
    };
    // when in mag phase mode, don't perform the coordinate rotation
    if (s.mode == PmsmControllerMode::kVoltageMagPhase) {
      // i.e., phase=0
      phase_cs = {.cos = 1.0f, .sin = 0.0f};
    }
    InverseDqTransform(phase_cs, s.v_dq_limited, s.v_abc);
  }
  // if not, we should be in one of the direct phase voltage control modes
  else if (s.mode == PmsmControllerMode::kVoltageAbc) {
    s.v_abc = {
        .a = s.arg1,
        .b = s.arg2,
        .c = s.arg3,
    };
  } else {
    // logical error!
  }

  // ===== Calculate phase duty cycles =====
  const float v_bus_recip = 1.0f / s.v_bus_filt;
  SpaceVectorModulation(s.v_abc, s.duty_abc, s.v_bus_filt, v_bus_recip);
}