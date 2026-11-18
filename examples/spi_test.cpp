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
#include "ptl/gpio/gpio_pad.hpp"
#include "ptl/gpio/scoped_gpio.hpp"
#include "ptl/spi/spi.hpp"

#include <boards/sparkfun_thingplus_rp2350.h>
#include <pico/stdlib.h>
#include <pico/time.h>

#define RFM95_REG_VERSION 0x42
#define RFM95_EXPECTED_VERSION 0x12

constinit auto spi0 = ptl::Spi<0>{};

constinit auto spi0_cs_pin = ptl::Gpio<12>{};
constinit auto spi0_rst_pin = ptl::Gpio<11>{};

constinit auto spi0_tx_gpio = ptl::Gpio<PICO_DEFAULT_SPI_TX_PIN>{};
constinit auto spi0_rx_gpio = ptl::Gpio<PICO_DEFAULT_SPI_RX_PIN>{};
constinit auto spi0_sck_gpio = ptl::Gpio<PICO_DEFAULT_SPI_SCK_PIN>{};

auto init_pins() noexcept -> void
{
   spi0_tx_gpio.set_function(ptl::GpioFunction::spi);
   spi0_rx_gpio.set_function(ptl::GpioFunction::spi);
   spi0_sck_gpio.set_function(ptl::GpioFunction::spi);

   spi0_rx_gpio.set_pull(ptl::GpioPull::none);
   spi0_tx_gpio.set_pull(ptl::GpioPull::none);

   // RFM95W CS pin.
   spi0_cs_pin.init();
   spi0_cs_pin.set_direction_output();
   spi0_cs_pin.output_high();

   // RFM95W RST pin.
   spi0_rst_pin.init();
   spi0_rst_pin.set_direction_output();
   spi0_rst_pin.output_high();
}

auto init_spi() noexcept -> void
{
   // Change settings while not enabled.
   spi0.init();
   // Must enable before use.
   spi0.enable();
}

static void rfm95_reset()
{
   spi0_rst_pin.output_low(); // assert reset (active-low)
   sleep_ms(10);
   spi0_rst_pin.output_high(); // release reset
   sleep_ms(10);               // allow module to boot before talking SPI
}

static uint8_t rfm95_read_register(std::uint8_t addr)
{
   auto scoped_gpio = ptl::ScopedGpio<12>{};
   // spi0_cs_pin.set_output_low();
   spi0.write(addr);
   auto val = spi0.read(std::uint8_t{0x00});
   // spi0_cs_pin.set_output_high();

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
         printf("RFM95W detected, RegVersion = 0x%02X\n", version);
      }
      else
      {
         printf(
            "Unexpected RegVersion = 0x%02X (expected 0x%02X) - check wiring\n", version,
            RFM95_EXPECTED_VERSION);
      }
      // printf("looping");
      sleep_ms(1000);
   }
}
