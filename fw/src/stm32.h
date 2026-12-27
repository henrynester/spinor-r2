#pragma once

#include <cstdint>
#include <iterator>

#include "constants.h"

extern "C" {
#include <libopencm3/cm3/dwt.h>
#include <libopencm3/stm32/adc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/spi.h>
}

struct PinArgs {
  uint32_t port;
  uint16_t pin;
  uint8_t mode;
  uint8_t pull = GPIO_PUPD_NONE;
  bool initial_state = false;
  uint8_t alternate_num = GPIO_AF0;
  uint8_t speed = GPIO_OSPEED_LOW;
};
template <PinArgs args>
class Pin {
 public:
  void Init() {
    if constexpr (args.mode == GPIO_MODE_OUTPUT) {
      if constexpr (args.initial_state) {
        gpio_set(args.port, args.pin);
      } else {
        gpio_clear(args.port, args.pin);
      }
    }

    if constexpr (args.mode == GPIO_MODE_AF) {
      gpio_set_af(args.port, args.alternate_num, args.pin);
    }

    if constexpr (args.speed != GPIO_OSPEED_LOW) {
      gpio_set_output_options(args.port, GPIO_OTYPE_PP, args.speed, args.pin);
    }

    gpio_mode_setup(args.port, args.mode, args.pull, args.pin);
  }
  void Write(bool state) {
    if constexpr (args.mode == GPIO_MODE_OUTPUT) {
      if (state) {
        gpio_set(args.port, args.pin);
      } else {
        gpio_clear(args.port, args.pin);
      }
    } else {
      static_assert(false);
    }
  }
  if constexpr (args.mode == GPIO_MODE_INPUT) {
    bool Read() {
      if constexpr (args.mode == GPIO_MODE_INPUT) {
        return static_cast<bool>(gpio_get(args.port, args.pin));
      } else {
        static_assert(false);
      }
    }
  }
};

struct SpiArgs {
  uint32_t spi;
  uint16_t clockdiv;
  PinArgs nss;
  PinArgs sck;
  PinArgs miso;
  PinArgs mosi;
};
template <SpiArgs args>
class SpiBus {
 public:
  void Init() {
    spi_init_master(
        args.spi,
        args.clockdiv,  // choose SPI instance and clock rate from args
        SPI_CR1_CPOL_CLK_TO_0_WHEN_IDLE,            // CPOL=0
        SPI_CR1_CPHA_CLK_TRANSITION_2,              // CPHA=1
        SPI_CR1_MSBFIRST);                          // MSB first
    spi_set_data_size(args.spi, SPI_CR2_DS_16BIT);  // 16-bit transaction length
    spi_enable(args.spi);  // SPI data register is "hot" and will clock
                           // transactions in/out
    // Configure GPIO after peripheral is set up
    Deselect();  // NSS high
    nss_pin.Init();
    sck_pin.Init();
    miso_pin.Init();
    mosi_pin.Init();
  }

  void Select() { nss_pin.Write(false); }

  void Deselect() { nss_pin.Write(true); }

  uint16_t Transfer(uint16_t tx_data) {
    uint16_t rx_data = spi_xfer(args.spi, tx_data);
    // SEGGER_RTT_printf(0, "tx: %04x, rx: %04x\n", tx_data, rx_data);
    return rx_data;
  }

 private:
  Pin<args.nss> nss_pin;
  Pin<args.sck> sck_pin;
  Pin<args.miso> miso_pin;
  Pin<args.mosi> mosi_pin;
};

class Adc {
 public:
  void Init() {
    // ADC Clock configuration
    // Device DS 5.3.19 ADC Characteristics: ADC clock is max 52MHz
    // Use synchronous clock of AHB clock div 4. Asynchronous clock allows
    // getting closer to max clock but we have a buggy peripheral with many
    // errata.
    // this also meets the constraint for ADC clock <= AHB clock / 4 which
    // applies only when doing injected conversion
    // see RM 21.4.3 ADC Clocks
    adc_set_clk_source(ADC1, ADC_CCR_CKMODE_DIV4);

    // turn on ADC power supplies
    adc_disable_deeppwd(ADC1);
    adc_enable_regulator(ADC1);
    // wait for 20us regulator startup time
    //  delay(20);
    // perform ADC offset calibration
    adc_calibrate(ADC1);

    adc_power_on(ADC1);

    // turn on internal voltage reference
    adc_enable_vrefint();

    // Discontinuous mode (RM 21.4.20)
    // Injected: 1 channel per trigger, looping around sequence
    // Regular: n channels per trigger, looping around sequence
    adc_enable_discontinuous_mode_regular(ADC1, 1);
    adc_enable_discontinuous_mode_injected(ADC1);

    // set up regular and injected conversion sequences
    constexpr uint8_t kAdcChannelMotorTemperature = 1;
    constexpr uint8_t kAdcChannelFetTemperature = 2;
    constexpr uint8_t kAdcChannelVbus = 3;
    constexpr uint8_t kAdcChannelIa = 12;
    constexpr uint8_t kAdcChannelIb = 12;
    constexpr uint8_t kAdcChannelIc = 12;
    constexpr uint8_t kAdcChannelVrefInt = ADC_CHANNEL_VREF;

    uint8_t kAdc1RegularChannels[] = {kAdcChannelMotorTemperature,
                                      kAdcChannelFetTemperature,
                                      kAdcChannelVrefInt};
    adc_set_regular_sequence(ADC1, std::size(kAdc1RegularChannels),
                             kAdc1RegularChannels);

    uint8_t kAdc1InjectedChannels[] = {kAdcChannelIa, kAdcChannelVbus};
    uint8_t kAdc2InjectedChannels[] = {kAdcChannelIb};
    uint8_t kAdc3InjectedChannels[] = {kAdcChannelIc};
    adc_set_injected_sequence(ADC1, std::size(kAdc1InjectedChannels),
                              kAdc1InjectedChannels);

    // set sample time for each channel (cf DS Table 67 Maximum ADC R_AIN)

    // current sense RC filters have 100R impedance + DRV8353FS output impedance
    // of ~10^2 ohm
    // slow channel 470R @ 60Mhz, 12bit res => 12.5 cyc
    adc_set_sample_time(ADC1, kAdcChannelIa, ADC_SMPR_SMP_12DOT5CYC);
    // reference dividers have impedance ~4.7k or less
    // fast channel 4.7k => 92.5cyc
    adc_set_sample_time(ADC1, kAdcChannelMotorTemperature,
                        ADC_SMPR_SMP_92DOT5CYC);
    adc_set_sample_time(ADC1, kAdcChannelFetTemperature,
                        ADC_SMPR_SMP_92DOT5CYC);
    adc_set_sample_time(ADC1, kAdcChannelVbus, ADC_SMPR_SMP_92DOT5CYC);

    // vrefint takes 4us to settle after sampling
    adc_set_sample_time(ADC1, kAdcChannelVrefInt, ADC_SMPR_SMP_247DOT5CYC);

    // trigger ADC injected conversions on TIM1 output compare 4
    // ADC1: both edges.
    // - rising edge triggers first conversion of i_a
    // - falling edge triggers second conversion of v_bus
    // ADC2,3: rising edge only.
    adc_enable_external_trigger_injected(ADC1, ADC12_JSQR_JEXTSEL_TIM1_TRGO2,
                                         ADC_JSQR_JEXTEN_BOTH_EDGES);

    // ADC becomes triggerable
    adc_start_conversion_injected(ADC1);
  }
};

class Canfd {
  void Init() {}
}

inline void
DelayMicros(const uint32_t micros) {
  const uint32_t tick_0 = dwt_read_cycle_counter();
  const uint32_t dt_ticks = micros * (kClockFrequency / 1'000'000);
  // uint16_t subtraction handles overflow
  while ((dwt_read_cycle_counter() - tick_0) < dt_ticks);
}