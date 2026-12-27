#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "pmsm_sim.h"

inline std::string_view GetTestName() {
  return static_cast<std::string_view>(
      doctest::detail::g_cs->currentTest->m_name);
}

TEST_SUITE("ControllerSimulation" * doctest::skip(true)) {
  TEST_CASE("VoltageAbc") {
    PmsmSimContext ctx(GetTestName());

    // apply + voltage to C coil wrt. A & B. Coil should turn CW to -60deg
    // phase.
    ctx.ApplyCommand(PmsmControllerMode::kVoltageAbc, 0.0f, 0.0f, 1.0f);
    ctx.Run(0.1f);
    CHECK(ctx.m.s.phase ==
          doctest::Approx(4.0f / 3.0f * std::numbers::pi).epsilon(0.01));
  }

  TEST_CASE("VoltageDq") {
    PmsmSimContext ctx(GetTestName());

    // apply q-axis voltage and check appropriate terminal speed
    const float vq = 0.25f;
    const float expect_velocity = vq / ctx.m.p.torque_constant;
    ctx.ApplyCommand(PmsmControllerMode::kVoltageDq, 0.0f, vq, 0.0f);

    ctx.Run(0.1);
    CHECK(ctx.m.s.velocity == doctest::Approx(expect_velocity).epsilon(0.10));
  }

  TEST_CASE("CurrentDq") {
    PmsmSimContext ctx(GetTestName());

    // apply q-axis current and check for tracking the step
    // we fight a slightly weaker external torque to keep vel down
    const float torque = 1.0f;
    const float i_q = torque / ctx.m.p.torque_constant;
    ctx.ApplyCommand(PmsmControllerMode::kCurrentDq, 0.0f, i_q, 0.0f);

    ctx.ApplyExternalTorque(-0.90 * torque);
    ctx.Run(0.1);
    CHECK(ctx.m.s.i_dq_q == doctest::Approx(i_q).epsilon(0.05));
  }

  TEST_CASE("Position") {
    PmsmSimContext ctx(GetTestName());

    const float expect_pos = 2.0f * std::numbers::pi_v<float>;
    const float expect_vel = 0.0f;
    ctx.ApplyCommand(PmsmControllerMode::kPosVelTorque,  //
                     expect_pos, expect_vel, NAN);
    ctx.Run(0.3);
    CHECK(ctx.m.s.position == doctest::Approx(expect_pos).epsilon(0.01));
    CHECK(ctx.m.s.velocity == doctest::Approx(expect_vel).epsilon(0.01));
  }

  TEST_CASE("Velocity") {
    PmsmSimContext ctx(GetTestName());

    const float time = 0.5f;
    const float expect_vel = 20.0f;
    const float expect_pos = expect_vel * time;
    ctx.ApplyCommand(PmsmControllerMode::kPosVelTorque,  //
                     NAN, expect_vel, NAN);
    ctx.Run(time);
    CHECK(ctx.m.s.position == doctest::Approx(expect_pos).epsilon(0.01));
    CHECK(ctx.m.s.velocity == doctest::Approx(expect_vel).epsilon(0.01));
  }
}