/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/Gpio.hpp"
#include "picocpp/spi/Spi.hpp"

#include <pico/stdlib.h>
#include <pico/time.h>

#include <array>

constinit auto spi0_tx_gpio = picocpp::Gpio{PICO_DEFAULT_SPI_TX_PIN};
constinit auto spi0_rx_gpio = picocpp::Gpio{PICO_DEFAULT_SPI_RX_PIN};
constinit auto spi0_sck_gpio = picocpp::Gpio{PICO_DEFAULT_SPI_SCK_PIN};

auto init_pins() noexcept -> void
{
   spi0_tx_gpio.set_function(picocpp::GpioFunction::SPI);
   spi0_rx_gpio.set_function(picocpp::GpioFunction::SPI);
   spi0_sck_gpio.set_function(picocpp::GpioFunction::SPI);
}

auto init_spi() noexcept -> void
{
   auto config = picocpp::SpiConfig{
      .baudrate_hz = picocpp::SpiConfig::default_baud_rate,
      .cpol = picocpp::SpiClockPolarity::idle_high,
      .cpha = picocpp::SpiClockPhase::second_edge,
      .data_bits = 8};

   // Change settings while not enabled.
   picocpp::spi_controller_0.init(config);
   // Must enable before use.
   picocpp::spi_controller_0.enable();
}

static auto tx_data = std::array<std::uint8_t, 1>{0};

int main()
{
   stdio_init_all();
   init_pins();
   init_spi();

   while (true)
   {
      auto rx_data = picocpp::spi_controller_0.transfer_n<1>(tx_data);
      printf("TX: %i, RX: %i\n", tx_data[0], rx_data[0]);
      ++tx_data[0];
      sleep_ms(1000);
   }
}
