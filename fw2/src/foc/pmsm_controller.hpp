#ifndef PMSM_CONTROLLER_HPP
#define PMSM_CONTROLLER_HPP

#include "foc/foc_math.hpp"
#include "params.hpp"

enum class PmsmControllerMode {
  kPosVelTorque,
  kCurrentDq,
  kVoltageDq,
  kVoltageMagPhase,
  kVoltageAbc,
  kDutyAbc,
};
struct PmsmControllerState {
    float position;
 float velocity;
 float torque;
 float ref_position;
 float torque_limited;
 float position_err_integral;
 float rotor_position_input;
 float rotor_position;
 float rotor_velocity;
 float phase;
 float phase_velocity;
 Abc i_abc;
 Dq i_dq;
 Dq ref_i_dq;
 Dq ref_i_dq_filt;
 Dq i_dq_err_integral;
 Abc duty_abc;
 Abc v_abc;
 Dq v_dq;
 Dq v_dq_limited;
 float v_bus_filt;
 float mech_power;
 float elec_power;
 float efficiency;
 PmsmControllerMode mode;
 float arg1;
 float arg2;
 float arg3;
};

class PmsmController {
 public:
  PmsmControllerState s{};

  struct Input {
    Abc i_abc;
    float rotor_position;
    float v_bus_filt;
    PmsmControllerMode mode;
    float arg1, arg2, arg3;
  };

  PmsmController(Params* const params) : params(params) {};

  void Update(const Input& input);

 private:
  Params* const params;
};

#endif