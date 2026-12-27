#pragma once

#include "foc_math.h"
#include "hnlib/serdes.h"
#include "params.h"

enum class PmsmControllerMode {
  kPosVelTorque,
  kCurrentDq,
  kVoltageDq,
  kVoltageMagPhase,
  kVoltageAbc,
  kDutyAbc,
};
#define RFL_PMSMCONTROLLERSTATE(X) \
  X(position, float)               \
  X(velocity, float)               \
  X(torque, float)                 \
  X(ref_position, float)           \
  X(torque_limited, float)         \
  X(position_err_integral, float)  \
  X(rotor_position_input, float)   \
  X(rotor_position, float)         \
  X(rotor_velocity, float)         \
  X(phase, float)                  \
  X(phase_velocity, float)         \
  X(i_abc, Abc)                    \
  X(i_dq, Dq)                      \
  X(ref_i_dq, Dq)                  \
  X(ref_i_dq_filt, Dq)             \
  X(i_dq_err_integral, Dq)         \
  X(duty_abc, Abc)                 \
  X(v_abc, Abc)                    \
  X(v_dq, Dq)                      \
  X(v_dq_limited, Dq)              \
  X(v_bus_filt, float)             \
  X(mech_power, float)             \
  X(elec_power, float)             \
  X(efficiency, float)             \
  X(mode, PmsmControllerMode)      \
  X(arg1, float)                   \
  X(arg2, float)                   \
  X(arg3, float)

HNLIB_GEN_REFLECT(PmsmControllerState, RFL_PMSMCONTROLLERSTATE)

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