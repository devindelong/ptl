/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/gpio/gpio.hpp"
#include "ptl/gpio/gpio_function.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/gpio/scoped_gpio.hpp"
#include "ptl/spi/spi.hpp"

#include <boards/sparkfun_thingplus_rp2350.h>
#include <pico/stdlib.h>
#include <pico/time.h>

#include <cstdio>

#define RFM95_REG_VERSION 0x42
#define RFM95_EXPECTED_VERSION 0x12

using Spi = ptl::Spi<0>;
using SpiPins =
   ptl::GpioGroup<PICO_DEFAULT_SPI_TX_PIN, PICO_DEFAULT_SPI_RX_PIN, PICO_DEFAULT_SPI_SCK_PIN>;
using SpiCsPin = ptl::Gpio<12>;
using SpiRstPin = ptl::Gpio<11>;

auto init_pins() noexcept -> void
{
   SpiPins::set_function(ptl::GpioFunction::spi);

   // RFM95W CS pin.
   SpiCsPin::init();
   SpiCsPin::set_direction_output();
   SpiCsPin::output_high();

   // RFM95W RST pin.
   SpiRstPin::init();
   SpiRstPin::set_direction_output();
   SpiRstPin::output_high();
}

auto init_spi() noexcept -> void
{
   // Change settings while not enabled.
   Spi::init();
   // Must enable before use.
   Spi::enable();
}

static void rfm95_reset()
{
   SpiRstPin::output_low(); // assert reset (active-low)
   sleep_ms(10);
   SpiRstPin::output_high(); // release reset
   sleep_ms(10);             // allow module to boot before talking SPI
}

static uint8_t rfm95_read_register(std::uint8_t addr)
{
   auto chip_select = ptl::ScopedGpioLow<SpiCsPin>{};
   Spi::write(addr);
   auto val = Spi::read(std::uint8_t{0x00});

   return val;
}

int main()
{
   stdio_init_all();
   init_pins();
   init_spi();
   rfm95_reset();

   while (true)
   {
      uint8_t version = rfm95_read_register(RFM95_REG_VERSION);

      if (version == RFM95_EXPECTED_VERSION)
      {
         std::printf("RFM95W detected, RegVersion = 0x%02X\n", version);
      }
      else
      {
         std::printf(
            "Unexpected RegVersion = 0x%02X (expected 0x%02X) - check wiring\n", version,
            RFM95_EXPECTED_VERSION);
      }
      sleep_ms(1000);
   }
}
