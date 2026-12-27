#pragma once

#include <algorithm>
#include <cstdint>

#include "SEGGER_RTT.h"

extern "C" {
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/timer.h>
}

#include "constants.h"
#include "stm32.h"

class Drv8353fs {
 public:
  struct Status {
    enum class Error {
      Ok,
      ConfigureFailed,
      GateDriverFault,
    };

    Error error = Error::Ok;

    bool enabled = false;
    bool hiz = false;

    uint16_t pwm_abc[3] = {0, 0, 0};

    struct FaultFlags {
      // fault register 1
      bool vds_ocp = false;
      bool gdf = false;
      bool uvlo = false;
      bool otsd = false;
      bool vds_ha = false;
      bool vds_la = false;
      bool vds_hb = false;
      bool vds_lb = false;
      bool vds_hc = false;
      bool vds_lc = false;
      // fault register 2
      bool sa_oc = false;
      bool sb_oc = false;
      bool sc_oc = false;
      bool otw = false;
      bool gduv = false;
      bool vgs_ha = false;
      bool vgs_la = false;
      bool vgs_hb = false;
      bool vgs_lb = false;
      bool vgs_hc = false;
      bool vgs_lc = false;
    };

    FaultFlags fault_flags = {};
    bool fault_flags_or = false;
    bool fault_signal = false;
  };
  struct Config {
    uint16_t idrive_hs_pos_mA = 0;
    uint16_t idrive_hs_neg_mA = 0;
    uint16_t idrive_ls_pos_mA = 0;
    uint16_t idrive_ls_neg_mA = 0;

    uint16_t deadtime_ns = 0;

    uint16_t vds_trip_level_mV = 0;
    uint16_t csa_trip_level_mV = 0;
  };

  Status status;
  Config config;

  void Init() {
    enable_pin.Init();
    nhiz_pin.Init();
    nfault_pin.Init();

    InitPwm();

    pwm_a_pin.Init();
    pwm_b_pin.Init();
    pwm_c_pin.Init();

    spi_bus.Init();  // initializes nss inside
  }

  void SetHiz(bool hiz) {
    // TODO: sequencing: PWM must be flat before turning off HIZ signal
    nhiz_pin.Write(!hiz);
    status.hiz = hiz;
  }

  void Enable() {
    // TODO: sequencing: PWM must be flat and HIZ set before enabling gate drive
    // IC
    enable_pin.Write(true);
    status.enabled = true;
    // delay for chip to start up
    DelayMicros(2000);  // 1ms typ
    Configure();        // registers reset after each disable/enable cycle
    // SetHiz(false);
  }

  void Disable() {
    enable_pin.Write(false);
    status.enabled = false;
  }

  void ReadStatus() {
    // check if nfault pin is low
    ReadFaultPin();
    // check status registers
    uint16_t fault_status_1 = ReadRegister(Registers::FaultStatus1);
    uint16_t fault_status_2 = ReadRegister(Registers::FaultStatus2);

    SEGGER_RTT_printf(0, "Fault Status: %04X, %04X\n", fault_status_1,
                      fault_status_2);

    status.fault_flags_or = fault_status_1 & (1 << 10);
    status.fault_flags.vds_ocp = fault_status_1 & (1 << 9);
    status.fault_flags.gdf = fault_status_1 & (1 << 8);
    status.fault_flags.uvlo = fault_status_1 & (1 << 7);
    status.fault_flags.otsd = fault_status_1 & (1 << 6);
    status.fault_flags.vds_ha = fault_status_1 & (1 << 5);
    status.fault_flags.vds_la = fault_status_1 & (1 << 4);
    status.fault_flags.vds_hb = fault_status_1 & (1 << 3);
    status.fault_flags.vds_lb = fault_status_1 & (1 << 2);
    status.fault_flags.vds_hc = fault_status_1 & (1 << 1);
    status.fault_flags.vds_lc = fault_status_1 & (1 << 0);

    status.fault_flags.sa_oc = fault_status_2 & (1 << 10);
    status.fault_flags.sb_oc = fault_status_2 & (1 << 9);
    status.fault_flags.sc_oc = fault_status_2 & (1 << 8);
    status.fault_flags.otw = fault_status_2 & (1 << 7);
    status.fault_flags.gduv = fault_status_2 & (1 << 6);
    status.fault_flags.vgs_ha = fault_status_2 & (1 << 5);
    status.fault_flags.vgs_la = fault_status_2 & (1 << 4);
    status.fault_flags.vgs_hb = fault_status_2 & (1 << 3);
    status.fault_flags.vgs_lb = fault_status_2 & (1 << 2);
    status.fault_flags.vgs_hc = fault_status_2 & (1 << 1);
    status.fault_flags.vgs_lc = fault_status_2 & (1 << 0);
  }

  void ClearFaults() {
    uint16_t driver_control = ReadRegister(Registers::DriverControl);
    // writing one to this bit clears all faults
    driver_control |= DriverControl_CLR_FLT;
    WriteRegister(Registers::DriverControl, driver_control);
  }

  void EnableCsaCalibration(bool enable) {
    uint16_t csa_control = ReadRegister(Registers::CsaControl);
    // when these bits are set, the currsense amps are in calibration mode
    // (inputs shorted)
    uint16_t mask =
        CsaControl_CSA_CAL_A | CsaControl_CSA_CAL_B | CsaControl_CSA_CAL_C;
    if (enable) {
      csa_control |= mask;
    } else {
      csa_control &= ~mask;
    }
    WriteRegister(Registers::CsaControl, csa_control);
  }

  struct Abc {
    float a = 0.0;
    float b = 0.0;
    float c = 0.0;
  };
  void WritePwm(const Abc& duty_abc) {
    // convert duty from 0..1 to timer PWM values (constrain jic)
    auto map_pwm = [](const float duty) -> uint16_t {
      return std::clamp<uint16_t>(
          static_cast<uint16_t>(duty * static_cast<float>(kPwmValueMax)),  //
          0, kPwmValueMax);
    };

    // convert to PWM value
    uint16_t pwm_abc[3] = {0, 0, 0};
    pwm_abc[0] = map_pwm(duty_abc.a);
    pwm_abc[1] = map_pwm(duty_abc.b);
    pwm_abc[2] = map_pwm(duty_abc.c);

    // write to timer compare registers
    timer_set_oc_value(TIM1, TIM_OC1, pwm_abc[0]);
    timer_set_oc_value(TIM1, TIM_OC2, pwm_abc[1]);
    timer_set_oc_value(TIM1, TIM_OC3, pwm_abc[2]);
  }

 private:
  void InitPwm() {
    timer_set_mode(TIM1,  //
                   TIM_CR1_CKD_CK_INT,
                   TIM_CR1_CMS_CENTER_1,  // center-aligned mode, outcompare
                                          // interrupt only when counting down
                   TIM_CR1_DIR_UP);       // start counting up
    // run timer clock at the system clock frequency
    timer_set_prescaler(TIM1, 0);
    timer_set_period(TIM1, kPwmValueMax);  // sets PWM frequency
    // start with counter at max so that all PWM are low
    timer_set_counter(TIM1, kPwmValueMax);

    // OCxREF signals are HIGH as long as counter < compare.
    timer_set_oc_mode(TIM1, TIM_OC1, TIM_OCM_PWM1);
    timer_set_oc_mode(TIM1, TIM_OC2, TIM_OCM_PWM1);
    timer_set_oc_mode(TIM1, TIM_OC3, TIM_OCM_PWM1);
    timer_set_oc_mode(TIM1, TIM_OC4, TIM_OCM_PWM1);

    // enable output compare outputs
    timer_enable_oc_output(TIM1, TIM_OC1);
    timer_enable_oc_output(TIM1, TIM_OC2);
    timer_enable_oc_output(TIM1, TIM_OC3);

    // zero out PWM values
    timer_set_oc_value(TIM1, TIM_OC1, 0);
    timer_set_oc_value(TIM1, TIM_OC2, 0);
    timer_set_oc_value(TIM1, TIM_OC3, 0);
    // ADC trigger from channel 4
    timer_enable_oc_output(TIM1, TIM_OC4);
    timer_set_oc_value(TIM1, TIM_OC4,
                       100);  // lil pulse on ADC trigger

    // set TRGO2 output of TIM1 to tim_oc4refc (cf RM 29.6.2)
    TIM1_CR2 |= (0b0111 << 20);

    // sets MOE (main output enable) bit in Break Deadtime Register
    // can use this to set outputs low for e-stop
    timer_enable_break_main_output(TIM1);

    // force an update event (UG bit in EGR register) so that timer settings
    // load into shadow registers
    timer_generate_event(TIM1, TIM_EGR_UG);
    // Timer starts running here:
    timer_enable_counter(TIM1);
  }

  static constexpr uint16_t kPwmValueMax = kClockFrequency / kPwmFrequency / 2;

  enum class Registers : uint16_t {
    FaultStatus1 = 0,
    FaultStatus2 = 1,
    DriverControl = 2,
    GateDriveHs = 3,
    GateDriveLs = 4,
    OcpControl = 5,
    CsaControl = 6,
  };

  void Configure() {
    constexpr uint16_t idrive_pos_mA_table[] =  //
        {50,  50,  100, 150, 300, 350, 400, 450,
         550, 600, 650, 700, 850, 900, 950, 1000};
    constexpr uint16_t idrive_neg_mA_table[] =  //
        {100,  100,  200,  300,  600,  700,  800,  900,
         1100, 1200, 1300, 1400, 1700, 1800, 1900, 2000};
    constexpr uint16_t deadtime_ns_table[] =  //
        {50, 100, 200, 400};
    constexpr uint16_t vds_ocp_trip_mV_table[] =  //
        {60,  70,  80,  90,  100, 200,  300,  400,
         500, 600, 700, 800, 900, 1000, 1500, 2000};
    constexpr uint16_t csa_ocp_trip_mV_table[] =  //
        {250, 500, 750, 1000};

    const auto map_choice = [](const auto& table, uint16_t choice) -> uint16_t {
      uint16_t i;
      for (i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (choice <= table[i]) {
          return i;
        }
      }
      return i - 1;
    };

    // determine register values from mixture of config & hardcoded
    uint16_t driver_control = DriverControl_OCP_ACT | DriverControl_OTW_REP |
                              DriverControl_PWM_MODE_3xPWM;

    uint16_t gate_drive_hs =
        GateDriveHs_LOCK_Unlocked |
        ((map_choice(idrive_pos_mA_table, config.idrive_hs_pos_mA) & 0b1111)
         << 4) |
        (map_choice(idrive_neg_mA_table, config.idrive_hs_neg_mA) & 0b1111);

    uint16_t gate_drive_ls =
        GateDriveLs_CBC | GateDriveLs_TDRIVE_1000ns |
        ((map_choice(idrive_pos_mA_table, config.idrive_ls_pos_mA) & 0b1111)
         << 4) |
        (map_choice(idrive_neg_mA_table, config.idrive_ls_neg_mA) & 0b1111);

    uint16_t ocp_control =
        ((map_choice(deadtime_ns_table, 400 /*config.deadtime_ns*/) & 0b11)
         << 8) |
        OcpControl_OCP_MODE_LatchedFault | OcpControl_OCP_DEG_4us |
        (map_choice(vds_ocp_trip_mV_table, config.vds_trip_level_mV) & 0b1111);

    uint16_t csa_control =
        CsaControl_VREF_DIV | CsaControl_CSA_GAIN_20x |
        (map_choice(csa_ocp_trip_mV_table, config.csa_trip_level_mV) & 0b11);

    // write register values and verify by reading back
    bool write_verify =
        WriteAndVerifyRegister(Registers::DriverControl, driver_control) &&
        WriteAndVerifyRegister(Registers::GateDriveHs, gate_drive_hs) &&
        WriteAndVerifyRegister(Registers::GateDriveLs, gate_drive_ls) &&
        WriteAndVerifyRegister(Registers::OcpControl, ocp_control) &&
        WriteAndVerifyRegister(Registers::CsaControl, csa_control);

    if (!write_verify) {
      status.error = Status::Error::ConfigureFailed;
    }
  }

  uint16_t ReadRegister(Registers reg) {
    uint16_t tx_data =
        kCommandRead | ((static_cast<uint16_t>(reg) << kCommandAddressShift) &
                        kCommandAddressMask);
    spi_bus.Select();
    uint16_t rx_data = spi_bus.Transfer(tx_data);
    spi_bus.Deselect();
    DelayMicros(1);  // 400ns NSS high minimum between transactions
    return rx_data & kCommandDataMask;
  }
  void WriteRegister(Registers reg, uint16_t value) {
    uint16_t tx_data = ((static_cast<uint16_t>(reg) << kCommandAddressShift) &
                        kCommandAddressMask) |
                       (value & kCommandDataMask);
    DelayMicros(1);  // 400ns NSS high minimum between transactions
    spi_bus.Select();
    spi_bus.Transfer(tx_data);
    spi_bus.Deselect();
  }
  bool WriteAndVerifyRegister(Registers reg, uint16_t value) {
    WriteRegister(reg, value);
    uint16_t readback = ReadRegister(reg);
    SEGGER_RTT_printf(0, "w: %04X, r: %04X\n", value, readback);
    return (readback == value);
  }
  void ReadFaultPin() { status.fault_signal = !nfault_pin.Read(); }

  SpiBus<{.spi = SPI2,
          .clockdiv = SPI_CR1_BAUDRATE_FPCLK_DIV_128,
          .nss = {.port = GPIOB,
                  .pin = GPIO12,
                  .mode = GPIO_MODE_OUTPUT,
                  .initial_state = true},
          .sck = {.port = GPIOB,
                  .pin = GPIO13,
                  .mode = GPIO_MODE_AF,
                  .alternate_num = GPIO_AF5},
          .miso = {.port = GPIOB,
                   .pin = GPIO14,
                   .mode = GPIO_MODE_AF,
                   .alternate_num = GPIO_AF5},
          .mosi = {.port = GPIOB,
                   .pin = GPIO15,
                   .mode = GPIO_MODE_AF,
                   .alternate_num = GPIO_AF5}}>
      spi_bus;

  Pin<{GPIOA, GPIO7, GPIO_MODE_OUTPUT}> enable_pin;
  Pin<{.port = GPIOA,
       .pin = GPIO11,
       .mode = GPIO_MODE_OUTPUT,
       .initial_state = false}>
      nhiz_pin;
  Pin<{GPIOA, GPIO12, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP}> nfault_pin;

  Pin<{.port = GPIOA,
       .pin = GPIO8,
       .mode = GPIO_MODE_AF,
       .alternate_num = GPIO_AF6}>
      pwm_a_pin;
  Pin<{.port = GPIOA,
       .pin = GPIO9,
       .mode = GPIO_MODE_AF,
       .alternate_num = GPIO_AF6}>
      pwm_b_pin;
  Pin<{.port = GPIOA,
       .pin = GPIO10,
       .mode = GPIO_MODE_AF,
       .alternate_num = GPIO_AF6}>
      pwm_c_pin;

  static constexpr uint16_t kCommandRead = 1 << 15;
  static constexpr uint16_t kCommandAddressMask = (0b1111) << 11;
  static constexpr uint16_t kCommandAddressShift = 11;
  static constexpr uint16_t kCommandDataMask = 0x7ff;

  static constexpr uint16_t DriverControl_OCP_ACT = 1 << 10;
  static constexpr uint16_t DriverControl_DIS_GDUV = 1 << 9;
  static constexpr uint16_t DriverControl_DIS_GDF = 1 << 8;
  static constexpr uint16_t DriverControl_OTW_REP = 1 << 7;
  static constexpr uint16_t DriverControl_PWM_MODE_6xPWM = 0b00 << 5;
  static constexpr uint16_t DriverControl_PWM_MODE_3xPWM = 0b01 << 5;
  static constexpr uint16_t DriverControl_PWM_MODE_1xPWM = 0b10 << 5;
  static constexpr uint16_t DriverControl_PWM_MODE_Indep = 0b11 << 5;
  static constexpr uint16_t DriverControl_1PWM_COM = 1 << 4;
  static constexpr uint16_t DriverControl_1PWM_DIR = 1 << 3;
  static constexpr uint16_t DriverControl_COAST = 1 << 2;
  static constexpr uint16_t DriverControl_BRAKE = 1 << 1;
  static constexpr uint16_t DriverControl_CLR_FLT = 1 << 0;

  static constexpr uint16_t GateDriveHs_LOCK_Locked = (0b110 << 8);
  static constexpr uint16_t GateDriveHs_LOCK_Unlocked = (0b011 << 8);

  static constexpr uint16_t GateDriveLs_CBC = 1 << 10;
  static constexpr uint16_t GateDriveLs_TDRIVE_500ns = (0b00 << 8);
  static constexpr uint16_t GateDriveLs_TDRIVE_1000ns = (0b01 << 8);
  static constexpr uint16_t GateDriveLs_TDRIVE_2000ns = (0b10 << 8);
  static constexpr uint16_t GateDriveLs_TDRIVE_4000ns = (0b11 << 8);

  static constexpr uint16_t OcpControl_TRETRY_8ms = 0 << 10;
  static constexpr uint16_t OcpControl_TRETRY_50us = 1 << 10;

  static constexpr uint16_t OcpControl_OCP_MODE_LatchedFault = 0b00 << 8;
  static constexpr uint16_t OcpControl_OCP_MODE_AutomaticRetry = 0b01 << 8;
  static constexpr uint16_t OcpControl_OCP_MODE_ReportOnly = 0b10 << 8;
  static constexpr uint16_t OcpControl_OCP_MODE_Silent = 0b11 << 8;

  static constexpr uint16_t OcpControl_OCP_DEG_1us = 0b00 << 4;
  static constexpr uint16_t OcpControl_OCP_DEG_2us = 0b01 << 4;
  static constexpr uint16_t OcpControl_OCP_DEG_4us = 0b10 << 4;
  static constexpr uint16_t OcpControl_OCP_DEG_8us = 0b11 << 4;

  static constexpr uint16_t CsaControl_CSA_FET = 1 << 10;
  static constexpr uint16_t CsaControl_VREF_DIV = 1 << 9;
  static constexpr uint16_t CsaControl_LS_REF = 1 << 8;
  static constexpr uint16_t CsaControl_CSA_GAIN_5x = 0b00 << 6;
  static constexpr uint16_t CsaControl_CSA_GAIN_10x = 0b01 << 6;
  static constexpr uint16_t CsaControl_CSA_GAIN_20x = 0b10 << 6;
  static constexpr uint16_t CsaControl_CSA_GAIN_40x = 0b11 << 6;
  static constexpr uint16_t CsaControl_DIS_SEN = 1 << 5;
  static constexpr uint16_t CsaControl_CSA_CAL_A = 1 << 4;
  static constexpr uint16_t CsaControl_CSA_CAL_B = 1 << 3;
  static constexpr uint16_t CsaControl_CSA_CAL_C = 1 << 2;
};
