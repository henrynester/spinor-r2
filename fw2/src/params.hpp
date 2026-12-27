#ifndef PARAMS_HPP
#define PARAMS_HPP

#include <cmath>
#include <numbers>
#include <cstdint>

constexpr float kPi = 3.141592653589793f;
constexpr float kHalfSqrtTwo = 0.7071067811865476f;

constexpr uint32_t kClockFrequency = 148'000'000;
constexpr uint32_t kPwmFrequency = 30'000;
constexpr float kPwmFrequencyFloat = static_cast<float>(kPwmFrequency);
constexpr float kPwmPeriod = 1.0f / kPwmFrequencyFloat;

struct SafetyParams {
  float i_abc_max;
  float v_bus_min;
  float v_bus_max;
  float fet_temp_max;
  float motor_temp_max;
  float controller_max_cpu;
};

struct ControllerParams {
  float duty_max = 0.80f;

  float pll_bw = 1000.0f;

  float foc_bw = 1000.0f;
  float foc_feedforward_frac = 0.50f;
  float foc_i_dq_ref_rate_limit = NAN;
  float foc_integral_limit = 10.0f;

  float bw = 100.0f;
  float k_p;
  float k_i;
  float k_d;
  float integral_limit = NAN;
  float torque_limit_slope = 5.0f / 25.0f;
  float torque_limit_zerocross = 25.0f;
  float torque_limit = 5.0f;
};

struct MotorParams {
  float phase_resistance = 480e-3f;
  float phase_inductance = 370e-6f;
  float torque_constant = 0.47f;
  float num_pole_pairs = 14.0f;
  float output_geardown = 8.0f;
};

struct CalibrationParams {
  float phase_offset;
  float phase_eccentricity;
  float decogging_torque;
};

struct ThermistorParams {
  float resistance_at_25c;
  float beta;
  float filter_bw;
};

struct SystemParams {
  float v_bus_filter_bw;
  float fet_thermistor;
  float motor_thermistor;
};

struct DerivedParams {
  float recip_torque_constant;
  float i_dq_ref_delta_max;
  float pll_kp;
  float pll_ki;
  float foc_k_p;
  float foc_k_i;
};

struct Params {
  CalibrationParams calibration;
  ControllerParams controller;
  MotorParams motor;
  SafetyParams safety;
  SystemParams system;
  DerivedParams derived;

  void UpdateDerivedParams() {
    derived.recip_torque_constant = 1.0f / motor.torque_constant;

    derived.i_dq_ref_delta_max =
        kPwmPeriod * controller.foc_i_dq_ref_rate_limit;

    // critically damped PLL
    derived.pll_kp =
        2.0f * 2.0f * kPi* controller.pll_bw;
    derived.pll_ki = 0.25f * derived.pll_kp * derived.pll_kp;

    // R-L circuit pole cancellation in FOC law
    derived.foc_k_p = 2.0f * kPi* controller.foc_bw *
                      motor.phase_inductance;
    derived.foc_k_i = 2.0f * kPi* controller.foc_bw *
                      motor.phase_resistance;

    // derived.velocity_filter_alpha =
    //     controller.velocity_filter_bw / static_cast<float>(kPwmFrequency);
  }
};

#endif