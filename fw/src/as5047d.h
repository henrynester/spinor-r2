// TODO: use abstractions for pins and spi, that's it though
#pragma once

#include <cstdint>

extern "C" {
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/spi.h>
}

#include "stm32.h"

class As5047d {
 public:
  enum class Error {
    kOk,
    kBadParityReceived,
    kErrorFlagReceived,
    kParityError,
    kInvalidCommand,
    kFramingError,
    kFieldLow,
    kFieldHigh,
    kCordicOverflow,
    kOffsetLoopFailure,
  };
  uint16_t angle = 0x0000;
  uint8_t field_gain = 0x00;
  Error error = Error::kOk;

  void Init() {
    spi_bus.Init();
    // TODO: maybe don't delay here, or implement in nonblocking way
    DelayMicros(15'000);  // 10ms startup max
  }

  void ReadAngle() { ReadReg(kRegAnglecom, &angle); }

  void ReadStatus() {
    uint16_t error_flags, diagnostics_agc;
    ReadReg(kRegErrfl, &error_flags);
    ReadReg(kRegDiaagc, &diagnostics_agc);

    using enum Error;

    if (error_flags & kErrfl_Parerr) {
      error = kParityError;
    } else if (error_flags & kErrfl_Invcomm) {
      error = kInvalidCommand;
    } else if (error_flags & kErrfl_Frerr) {
      error = kFramingError;
    } else if (error_flags & kDiaagc_Cof) {
      error = kCordicOverflow;
    } else if (error_flags & kDiaagc_Lf) {
      error = kOffsetLoopFailure;
    } else if (error_flags & kDiaagc_Magh) {
      error = kFieldHigh;
    } else if (error_flags & kDiaagc_Magl) {
      error = kFieldLow;
    }

    field_gain = static_cast<uint8_t>(diagnostics_agc & kDiaagc_Agc);
  }

 private:
  static constexpr uint16_t kRegNop = 0x0000;
  static constexpr uint16_t kRegErrfl = 0x0001;
  static constexpr uint16_t kRegDiaagc = 0x3ffc;
  static constexpr uint16_t kRegMag = 0x3ffd;
  static constexpr uint16_t kRegAngleunc = 0x3ffe;
  static constexpr uint16_t kRegAnglecom = 0x3fff;

  static constexpr uint16_t kErrfl_Parerr = 1 << 2;
  static constexpr uint16_t kErrfl_Invcomm = 1 << 1;
  static constexpr uint16_t kErrfl_Frerr = 1 << 0;

  static constexpr uint16_t kDiaagc_Magl = 1 << 11;
  static constexpr uint16_t kDiaagc_Magh = 1 << 10;
  static constexpr uint16_t kDiaagc_Cof = 1 << 9;
  static constexpr uint16_t kDiaagc_Lf = 1 << 8;
  static constexpr uint16_t kDiaagc_Agc = 0x00ff;

  static constexpr uint16_t kParityMask = 1 << 15;
  static constexpr uint16_t kReadNotWriteMask = 1 << 14;
  static constexpr uint16_t kErrorMask = 1 << 14;
  static constexpr uint16_t kDataMask = 0x3fff;

  SpiBus < {
    .spi = SPI3, .clockdiv = SPI_CR1_BAUDRATE_FPCLK_DIV_16,
    .nss = {.port = GPIOA,
            .pin = GPIO15,
            .mode = GPIO_MODE_OUTPUT,
            .initial_state = true,
            .speed = GPIO_OSPEED_MED},
    .sck = {.port = GPIOB,
            .pin = GPIO3,
            .mode = GPIO_MODE_AF,
            .alternate_num = GPIO_AF6,
            .speed = GPIO_OSPEED_MED},
    .miso = {.port = GPIOB,
            .pin = GPIO4,
            .mode = GPIO_MODE_AF,
            .alternate_num = GPIO_AF6,
            .speed = GPIO_OSPEED_MED},
        .mosi = {.port=GPIOB, .pin=GPIO5, .mode=GPIO_MODE_AF, .alternate_num=GPIO_AF6, .speed=GPIO_OSPEED_MED}
  }> spi_bus;

  static bool IsOddParity(uint16_t data) {
    // fold and xor until overall parity (1=odd, 0=even) is contained in bit 0
    data ^= data >> 8;
    data ^= data >> 4;
    data ^= data >> 2;
    data ^= data >> 1;
    return static_cast<bool>(data & 1);
  }

  void ReadReg(uint16_t reg, uint16_t* const read) {
    // read command frame:
    // [15] even parity
    // [14] 1=read
    // [13:0] register address
    uint16_t tx_frame = reg & kDataMask;
    tx_frame |= kReadNotWriteMask;
    if (IsOddParity(tx_frame)) {
      tx_frame |= kParityMask;  // force even parity
    }

    // Perform first SPI bus transaction to send read command
    uint16_t rx_frame_nop = SpiTransfer(tx_frame);

    // Perform second SPI bus transaction as a dummy read of NOP register
    // we will get out the data requested in the prev cmd
    uint16_t rx_frame_reg =
        SpiTransfer(kRegNop | kReadNotWriteMask | kParityMask);

    *read = rx_frame_reg & kDataMask;

    using enum Error;
    if (rx_frame_nop & kErrorMask || rx_frame_reg & kErrorMask) {
      error = kErrorFlagReceived;
    } else if (rx_frame_nop != 0 || IsOddParity(rx_frame_nop) ||
               IsOddParity(rx_frame_reg)) {
      error = kBadParityReceived;
    }
  }

  uint16_t SpiTransfer(uint16_t tx_frame) {
    spi_bus.Select();
    // wait 350ns per AS5047D DS Fig. 12 SPI Timing
    DelayMicros(1);
    uint16_t rx_frame = spi_bus.Transfer(tx_frame);
    spi_bus.Deselect();
    // wait 350ns again, important for command to be processed
    DelayMicros(1);
    return rx_frame;
  }
};
