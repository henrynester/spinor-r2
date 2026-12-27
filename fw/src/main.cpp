// Include order:

// Associated header file

// C system headers

// C++ standard library headers

// Libraries' .h files
extern "C" {
#include <SEGGER_RTT.h>
#include <libopencm3/stm32/adc.h>
#include <libopencm3/stm32/flash.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
}

// Project's .h files
#include "as5047d.h"
#include "drv8353fs.h"
#include "stm32.h"

#define LED_PORT GPIOB
#define LED_RED_PIN GPIO10
#define LED_GRN_PIN GPIO11

As5047d encoder;
Drv8353fs gate_driver;
Adc adc;

int main() {
  auto rcc_cfg = rcc_clock_scale{
      .pllm = 3,  // PLL input freq (24MHz) / 3 = 8MHz (allowed 2.7-16MHz range)
      .plln = 37,  // PLL multiplication factor 37 * 8MHz = 296MHz
                   // (max 344MHz in range 1 w/o boost)
      .pllp = 2,
      .pllq = 2,
      .pllr = 2,  // PLL output / 2 = 148MHz < 150 MHz max in
                  // range 1. Could boost to 170MHz but
                  // power/heat
      .pll_source =
          RCC_PLLCFGR_PLLSRC_HSE,  // use HSE as PLL source (24MHz crystal osc)
      .hpre = 0,                   // no AHB division
      .ppre1 = 0,                  // no APB1 division
      .ppre2 = 0,                  // no APB2 division
      .vos_scale = PWR_SCALE1,     // frequency/voltage range 1
      .boost = false,              // no boost mode
      .flash_config =
          FLASH_ACR_ICEN | FLASH_ACR_DCEN |
          FLASH_ACR_PRFTEN,   // enable instruction, data cache and prefetching
      .flash_waitstates = 4,  // RM 3.3.3 Read access latency. 150MHz Range 1
                              // Normal => 4 wait states
      .ahb_frequency = 148'000'000,
      .apb1_frequency = 148'000'000,
      .apb2_frequency = 148'000'000};
  rcc_clock_setup_pll(&rcc_cfg);

  // stm32 requires turning on clock for each peripheral we intend to use
  // may want to insert delays to avoid local brownouts
  rcc_periph_clock_enable(RCC_GPIOA);
  rcc_periph_clock_enable(RCC_GPIOB);
  rcc_periph_clock_enable(RCC_SPI2);
  rcc_periph_clock_enable(RCC_SPI3);
  rcc_periph_clock_enable(RCC_TIM1);
  rcc_periph_clock_enable(RCC_ADC12);
  rcc_periph_clock_enable(RCC_ADC345);
  rcc_periph_reset_pulse(RST_GPIOA);
  rcc_periph_reset_pulse(RST_GPIOB);
  rcc_periph_reset_pulse(RST_SPI2);
  rcc_periph_reset_pulse(RST_SPI3);
  rcc_periph_reset_pulse(RST_TIM1);
  rcc_periph_reset_pulse(RST_ADC12);
  rcc_periph_reset_pulse(RST_ADC345);

  // used for micros delay, profiling
  dwt_enable_cycle_counter();

  SEGGER_RTT_Init();
  const char* buffer = "BEGIN\n";
  SEGGER_RTT_printf(0, buffer);

  // LED setup
  // both OFF (active LOW) to start
  gpio_set(LED_PORT, LED_RED_PIN);
  gpio_set(LED_PORT, LED_GRN_PIN);
  gpio_mode_setup(LED_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, LED_RED_PIN);
  gpio_mode_setup(LED_PORT, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, LED_GRN_PIN);

  adc.Init();

  encoder.Init();
  gate_driver.Init();
  gate_driver.Enable();
  if (gate_driver.status.error == Drv8353fs::Status::Error::Ok) {
    SEGGER_RTT_printf(0, "Config worked!\n");
  }

  while (1) {
    // encoder.ReadStatus();
    // SEGGER_RTT_printf(0, "Magnetic field gain: %d\n", encoder.field_gain);

    gate_driver.ReadStatus();
    SEGGER_RTT_printf(0, "%d\n", gate_driver.status.fault_flags_or);

    // adc_start_conversion_regular(ADC1);
    // while (!adc_eoc(ADC1));
    // uint16_t result = adc_read_regular(ADC1);
    // SEGGER_RTT_printf(0, "ADC: %d\n", result);

    // while (!adc_eoc_injected(ADC1));
    // ADC_ISR(ADC1) = ADC_ISR_JEOC;  // clear flag by writing 1
    // uint16_t result = adc_read_injected(ADC1, 1);

    gpio_toggle(LED_PORT, LED_GRN_PIN);
    DelayMicros(250'000);
  }
}
