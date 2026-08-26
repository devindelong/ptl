/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/Gpio.hpp"
#include "picocpp/Spi.hpp"

#include <pico/stdlib.h>
#include <pico/time.h>

#include <array>

namespace pcp = picocpp;

static auto spi0_controller = pcp::SpiController{0};

constinit auto spi0_tx_gpio = pcp::Gpio{PICO_DEFAULT_SPI_TX_PIN};
constinit auto spi0_rx_gpio = pcp::Gpio{PICO_DEFAULT_SPI_RX_PIN};
constinit auto spi0_sck_gpio = pcp::Gpio{PICO_DEFAULT_SPI_SCK_PIN};

auto init_pins() noexcept -> void
{
   spi0_tx_gpio.set_function(pcp::GpioFunction::SPI);
   spi0_rx_gpio.set_function(pcp::GpioFunction::SPI);
   spi0_sck_gpio.set_function(pcp::GpioFunction::SPI);
}

auto init_spi() noexcept -> void
{
   auto config = pcp::SpiConfig{
      .baudrate_hz = pcp::SpiConfig::default_baud_rate,
      .cpol = pcp::SpiClockPolarity::idle_high,
      .cpha = pcp::SpiClockPhase::second_edge,
      .data_bits = 8};

   // Change settings while not enabled.
   spi0_controller.init(config);
   // spi0_controller.enable_loopback();
   // Must enable before use.
   spi0_controller.enable();
}

static auto tx_data = std::array<std::uint8_t, 1>{0b10101010};
// static auto rx_data = std::array<std::uint8_t, 1>{};

int main()
{
   stdio_init_all();
   init_pins();
   init_spi();

   while (true)
   {
      auto rx_data = spi0_controller.transfer_n<1>(tx_data);
      // spi0_controller.write(tx_data);
      printf("TX: %i, RX: %i\n", tx_data[0], rx_data[0]);
      ++tx_data[0];
      sleep_ms(1000);
   }
}
