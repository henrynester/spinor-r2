
#include <fstream>

#include "constants.h"
#include "foc_math.h"
#include "hnlib/csv_writer.h"
#include "pmsm_controller.h"

#define RFL_PMSMSIMSTATE(X) \
  X(t, double)              \
  X(position, double)       \
  X(velocity, double)       \
  X(torque_em, double)      \
  X(torque_ext, double)     \
  X(torque_net, double)     \
  X(rotor_position, double) \
  X(rotor_velocity, double) \
  X(phase, double)          \
  X(phase_velocity, double) \
  X(i_abc_a, double)        \
  X(i_abc_b, double)        \
  X(i_abc_c, double)        \
  X(i_dq_d, double)         \
  X(i_dq_q, double)         \
  X(v_abc_a, double)        \
  X(v_abc_b, double)        \
  X(v_abc_c, double)        \
  X(v_dq_d, double)         \
  X(v_dq_q, double)         \
  X(mech_power, double)     \
  X(elec_power, double)     \
  X(efficiency, double)

HNLIB_GEN_REFLECT(PmsmSimState, RFL_PMSMSIMSTATE)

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

  std::ofstream outf;
  hnlib::serdes::CsvSerializer writer;

  PmsmSimContext(std::string_view filename);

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

template <>
struct hnlib::serdes::reflect<PmsmSimContext> {
  using T = PmsmSimContext;
  static constexpr auto fields = std::tuple{
      hnlib::serdes::MakeField("motor", &T::motor_state),
      hnlib::serdes::MakeField("controller", &T::controller_state),
  };
};