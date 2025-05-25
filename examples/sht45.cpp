/**
 * Copyright (c) 2020 Raspberry Pi (Trading) Ltd.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "pico/Gpio.hpp"
#include "pico/I2c.hpp"

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "pico/components/i2c/Sht45.hpp"

#include <cstdio>
#include <cstdint>

#include <cassert>
#include <array>
#include <hardware/gpio.h>
#include <limits>
#include <pico/error.h>
#include <tuple>
#include <chrono>
#include <print>
#include <expected>
#include <utility>
#include <type_traits>
#include <functional>
#include <bitset>
#include <bit>
#include <concepts>

#include <bit>
#include <cstdint>

// template <typename TimeRatio = std::milli>
// struct scoped_timer
// {
//   scoped_timer(std::string desc) : description(std::move(desc)) { }
//
//   ~scoped_timer()
//   {
//     auto end = std::chrono::steady_clock::now();
//     auto diff = std::chrono::duration<long double, TimeRatio>{end - begin};
//     std::print("scoped_timer ({}): {}\n", description, diff.count());
//   }
//
//   std::string description;
//   std::chrono::steady_clock::time_point begin{std::chrono::steady_clock::now()};
// };



// Modern C++ wrapper around pico i2c










///////////////////////////////////
// MAX1704x Register Definitions //
///////////////////////////////////
// All registers contain two bytes of data and span two addresses.
// Registers which are present on the MAX17048/49 only are prefixed with MAX17048_
#define MAX17043_VCELL 0x02     // R - 12-bit A/D measurement of battery voltage
#define MAX17043_SOC 0x04       // R - 16-bit state of charge (SOC)
#define MAX17043_MODE 0x06      // W - Sends special commands to IC
#define MAX17043_VERSION 0x08   // R - Returns IC version

#define MAX17048_HIBRT 0x0A     // R/W - (MAX17048/49) Thresholds for entering hibernate
#define MAX17043_CONFIG 0x0C    // R/W - Battery compensation (default 0x971C)
#define MAX17048_CVALRT 0x14    // R/W - (MAX17048/49) Configures vcell range to generate alerts (default 0x00FF)
#define MAX17048_CRATE 0x16     // R - (MAX17048/49) Charge rate 0.208%/hr
#define MAX17048_VRESET_ID 0x18 // R/W - (MAX17048/49) Reset voltage and ID (default 0x96__)
#define MAX17048_STATUS 0x1A    // R/W - (MAX17048/49) Status of ID (default 0x01__)
#define MAX17043_COMMAND 0xFE   // W - Sends special comands to IC

///////////////////////////////////
// MAX17043 Config Register Bits //
///////////////////////////////////
#define MAX17043_CONFIG_SLEEP (1 << 7)
#define MAX17043_CONFIG_ALSC 0x0040 // MAX17048/49 only
#define MAX17043_CONFIG_ALERT (1 << 5)
#define MAX17043_CONFIG_THRESHOLD 0

/////////////////////////////////////
// MAX17043 Mode Register Commands //
/////////////////////////////////////
#define MAX17043_MODE_QUICKSTART 0x4000 // On the MAX17048/49 this also clears the EnSleep bit

/////////////////////////////////
// MAX17048 Mode Register Bits //
/////////////////////////////////
#define MAX17048_MODE_ENSLEEP 0x2000 // W - _Enables_ sleep mode (the SLEEP bit in the CONFIG reg engages sleep)
#define MAX17048_MODE_HIBSTAT 0x1000 // R - indicates when the IC is in hibernate mode


// Both have




/*!
 * @brief Status register struct.
 *
 * RI RI (reset indicator) is set when the device powers up. Any time this bit
 * is set, the IC is not configured, so the model should be loaded and the bit
 * should be cleared.
 * VH (voltage high) is set when VCELL has been above ALRT.VALRTMAX.
 * VL (voltage low) is set when VCELL has been below ALRT.VALRTMIN.
 * VR (voltage reset) is set after the device has been reset if EnVr is set.
 * HD (SOC low) is set when SOC crosses the value in CONFIG.ATHD.
 * SC (1% SOC change) is set when SOC changes by at least 1% if CONFIG.ALSC is set.
 * EnVr (enable voltage reset alert) when set to 1 asserts the ALRT pin when a
 *      voltage-reset event occurs under the conditions described by the
 *      VRESET/ID register.
 */
struct Status
{
  union
  {
    struct
    {
      // LSB native (little endian), MSB over i2c (big endian)
      std::uint16_t RI: 1; /*!< Reset indicator. */
      std::uint16_t VH: 1; /*!< Voltage high. */
      std::uint16_t VL: 1; /*!< Voltage low. */
      std::uint16_t VR: 1; /*!< Voltage reset. */
      std::uint16_t HD: 1; /*!< SOC low. */
      std::uint16_t SC: 1; /*!< SOC change. */
      std::uint16_t EnVR: 1; /*!< Enable voltage reset alert. */
      std::uint16_t unused2: 1;

      // MSB native (little endian), LSB over i2c (big endian)
      std::uint16_t unused: 8;
    };

    std::byte data[2];
  };
};

// struct Mode
// {
//   union
//   {
//     struct
//     {
//       std::uint16_t
//     };
//
//     std::byte data[2];
//   };
// };

////////////////////////////////////////
// MAX17043 Command Register Commands //
////////////////////////////////////////

#define MAX17043_COMMAND_POR 0x5400

///////////////////////////////////////
// MAX17048 Hibernate Enable/Disable //
///////////////////////////////////////

#define MAX17048_HIBRT_ENHIB 0xFFFF // always use hibernate mode
#define MAX17048_HIBRT_DISHIB 0x0000 // disable hibernate mode

////////////////////////////////
// MAX1704x 7-Bit I2C Address //
////////////////////////////////

// Unshifted 7-bit I2C address. Becomes 0x6C for write and 0x6D for read.
constexpr auto MAX1704x_ADDRESS = std::uint8_t{0x36};

















constexpr auto TIME_ON = 100;
constexpr auto TIME_OFF_SHORT = 250;
constexpr auto TIME_OFF_LONG = 550;

constinit auto HEARTBEAT_LED_PIN = pico::Gpio{PICO_DEFAULT_LED_PIN};

constexpr auto I2C_NUM = PICO_DEFAULT_I2C;
constinit auto I2C_SDA_PIN = pico::Gpio{PICO_DEFAULT_I2C_SDA_PIN};
constinit auto I2C_SCL_PIN = pico::Gpio{PICO_DEFAULT_I2C_SCL_PIN};



constexpr auto RFM_SPI_NUM = PICO_DEFAULT_SPI; // 0
constinit auto RFM_SCK_PIN = pico::Gpio{PICO_DEFAULT_SPI_SCK_PIN}; // 2
constinit auto RFM_SDO_PIN = pico::Gpio{PICO_DEFAULT_SPI_TX_PIN}; // 3
constinit auto RFM_SDI_PIN = pico::Gpio{PICO_DEFAULT_SPI_RX_PIN}; // 4

auto& RFM_G0_PIN = pico::GPIO_20;
auto& RFM_CS_PIN = pico::GPIO_21;



auto& BUTTON_PIN = pico::GPIO_22;
auto& I2C_TEMP   = pico::I2C_1;


void button_handler(pico::Gpio gpio, pico::Gpio::IrqLevel event)
{
  if (event == pico::Gpio::IrqLevel::Rising)
  {
    printf("Button released\n");
    HEARTBEAT_LED_PIN.set_output_low();
  }
  else if (event == pico::Gpio::IrqLevel::Falling)
  {
    printf("Button pressed\n");
    HEARTBEAT_LED_PIN.set_output_high();
  }
}

void init_pins()
{

  // Heartbeat LED.
  HEARTBEAT_LED_PIN.init();
  HEARTBEAT_LED_PIN.set_direction(pico::GpioDirection::Out);

  // Temp i2c.
  I2C_SDA_PIN.set_function(pico::GpioFunction::I2C);
  I2C_SCL_PIN.set_function(pico::GpioFunction::I2C);

  // Button.
  BUTTON_PIN.init();
  BUTTON_PIN.set_direction(pico::GpioDirection::In);
  BUTTON_PIN.pull_up();
  BUTTON_PIN.set_irq_handler(button_handler);
  BUTTON_PIN.enable_irq(pico::GpioIrqLevel::Falling | pico::GpioIrqLevel::Rising);

  // gpio_init(INPUT_PIN);
  // gpio_set_dir(INPUT_PIN, GPIO_IN);
  // gpio_pull_up(INPUT_PIN);
  //
  // gpio_set_irq_enabled(INPUT_PIN, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
  // gpio_set_irq_callback(gpio_callback);

  // gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
  // gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
  // gpio_pull_up(I2C_SDA_PIN);
  // gpio_pull_up(I2C_SCL_PIN);

  // RFM_SCK_PIN.init();
  // RFM_SDO_PIN.init();
  // RFM_SDI_PIN.init();

  // RFM_SCK_PIN.set_function(pico::GpioFunction::SPI);
  // RFM_SDO_PIN.set_function(pico::GpioFunction::SPI);
  // RFM_SDI_PIN.set_function(pico::GpioFunction::SPI);

  // gpio_set_function(RFM_SCK_PIN, GPIO_FUNC_SPI);
  // gpio_set_function(RFM_SDO_PIN, GPIO_FUNC_SPI);
  // gpio_set_function(RFM_SDI_PIN, GPIO_FUNC_SPI);

  // RFM_CS_PIN.init();
  // RFM_RST_PIN.init();
  // RFM_G0_PIN.init();
  //
  // RFM_G0_PIN.set_direction(pico::GpioDirection::In);
  // RFM_CS_PIN.set_direction(pico::GpioDirection::Out);
  // RFM_RST_PIN.set_direction(pico::GpioDirection::Out);
}



int main()
{
  stdio_init_all();
  irq_set_enabled(IO_IRQ_BANK0, true);
  init_pins();

  I2C_TEMP.init(pico::I2cBaudRate::FastPlus);
  pico::Sht45 sht45{I2C_TEMP};

  while (true)
  {
    sht45.measure();
    HEARTBEAT_LED_PIN.set_output_high();
    sleep_ms(TIME_ON);

    HEARTBEAT_LED_PIN.set_output_low();
    sleep_ms(TIME_OFF_SHORT);

    HEARTBEAT_LED_PIN.set_output_high();
    sleep_ms(TIME_ON);

    HEARTBEAT_LED_PIN.set_output_low();
    sleep_ms(TIME_OFF_LONG);

    auto expected = sht45.read();
    if (expected.has_value())
    {
      auto& [temp, rh] = expected.value();
      printf("Temp: %f, RH: %f \n", temp * 9.0/5.0 + 32.0, rh);
    }
    else
    {
      printf("Could not read from SHT45 \n");
    }
  }
}
