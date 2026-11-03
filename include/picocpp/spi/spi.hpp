/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/spi/basic_spi.hpp"

#include <hardware/clocks.h>
#include <hardware/regs/addressmap.h>
#include <hardware/resets.h>
#include <hardware/structs/spi.h>

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace picocpp
{

// ---------------------------------------------------------------
// SPI baud rate divider table (clk_peri = 150 MHz)
// ---------------------------------------------------------------
//
// Requested  | Prescale | Postdiv | SCR | Achieved    | Error
// -----------|----------|---------|-----|-------------|----------
//  10 kHz    |    60    |   250   | 249 |     10,000  |   0.00%
//  25 kHz    |    24    |   250   | 249 |     25,000  |   0.00%
//  50 kHz    |    12    |   250   | 249 |     50,000  |   0.00%
// 100 kHz    |     6    |   250   | 249 |    100,000  |   0.00%
// 250 kHz    |     4    |   150   | 149 |    250,000  |   0.00%
// 500 kHz    |     2    |   150   | 149 |    500,000  |   0.00%
// 750 kHz    |     2    |   100   |  99 |    750,000  |   0.00%
//   1 MHz    |     2    |    75   | 74  |  1,000,000  |   0.00%
//   2 MHz    |     2    |    38   | 37  |  1,973,684  |  -1.32%
//   3 MHz    |     2    |    25   | 24  |  3,000,000  |   0.00%
//   4 MHz    |     2    |    19   | 18  |  3,947,368  |  -1.32%
//   5 MHz    |     2    |    15   | 14  |  5,000,000  |   0.00%
//   6 MHz    |     2    |    13   | 12  |  5,769,230  |  -3.85%
//   7 MHz    |     2    |    11   | 10  |  6,818,181  |  -2.60%
//   8 MHz    |     2    |    10   |  9  |  7,500,000  |  -6.25%
//   9 MHz    |     2    |     9   |  8  |  8,333,333  |  -7.41%
//  10 MHz    |     2    |     8   |  7  |  9,375,000  |  -6.25%
//  11 MHz    |     2    |     7   |  6  | 10,714,285  |  -2.60%
//  12 MHz    |     2    |     7   |  6  | 10,714,285  | -10.71%
//  13 MHz    |     2    |     6   |  5  | 12,500,000  |  -3.85%
//  14 MHz    |     2    |     6   |  5  | 12,500,000  | -10.71%
//  15 MHz    |     2    |     5   |  4  | 15,000,000  |   0.00%
//  16 MHz    |     2    |     5   |  4  | 15,000,000  |  -6.25%
//  17 MHz    |     2    |     5   |  4  | 15,000,000  | -11.76%
//  18 MHz    |     2    |     5   |  4  | 15,000,000  | -16.67%
//  19 MHz    |     2    |     4   |  3  | 18,750,000  |  -1.32%
//  20 MHz    |     2    |     4   |  3  | 18,750,000  |  -6.25%
//  21 MHz    |     2    |     4   |  3  | 18,750,000  | -10.71%
//  22 MHz    |     2    |     4   |  3  | 18,750,000  | -14.77%
//  23 MHz    |     2    |     4   |  3  | 18,750,000  | -18.48%
//  24 MHz    |     2    |     4   |  3  | 18,750,000  | -21.88%
//  25 MHz    |     2    |     3   |  2  | 25,000,000  |   0.00%
// ---------------------------------------------------------------

// ----------------------------------------------------------------------
// SPI baud rate bounds by clk_peri configuration
// ----------------------------------------------------------------------
//
// Configuration                              | Min baud    | Max baud
// -------------------------------------------|-------------|------------
// RP2040 @ 125 MHz (datasheet-nominal,       |             |
//   SDK default)                             | 1,922 Hz    | 62.5 MHz
// RP2040 @ 133 MHz (also-documented figure)  | 2,045 Hz    | 66.5 MHz
// RP2040 @ 200 MHz (officially certified     |             |
//   overclock, requires >= 1.15V regulator)  | 3,075 Hz    | 100 MHz
// RP2350 @ 150 MHz (nominal spec,            |             |
//   SDK default)                             | 2,306 Hz    | 75 MHz
//
// ----------------------------------------------------------------------

/**
 * @brief Convenient method for configuring the SPI module.
 */
struct SpiConfig
{
   static constexpr auto default_baud_rate = std::uint32_t{1'000'000};

   std::uint32_t baudrate_hz{default_baud_rate};
   SpiClockPolarity cpol{SpiClockPolarity::idle_low};
   SpiClockPhase cpha{SpiClockPhase::first_edge};
   std::uint8_t data_bits{8};
};

/**
 * @brief A C++ interface to the SPI hardware module.
 */
template <std::ptrdiff_t Address>
class SpiController : public BasicSpi<Address>
{

public:
   /**
    * @brief Initializes and configures the SPI module.
    * @detail This must be called once after boot.
    */
   auto init(SpiConfig const& config = {}) -> void
   {
      assert_reset();
      deassert_reset();
      configure(config);
      BasicSpi<Address>::enable_dma();
   }

   /**
    * @brief Reconfigure the SPI module with different settings.
    */
   auto configure(SpiConfig const& config) -> void
   {
      set_baudrate(config.baudrate_hz);
      BasicSpi<Address>::set_clock(config.cpol, config.cpha);
      BasicSpi<Address>::set_data_bits(config.data_bits);
   }

   /**
    * @brief Disabled the SPI module and asserts its reset state.
    */
   auto clear() noexcept -> void
   {
      BasicSpi<Address>::disable();
      BasicSpi<Address>::disable_dma();
      assert_reset();
   }

   /**
    * @brief Puts the SPI module into a reset state.
    */
   auto assert_reset() noexcept -> void { reset_block_num(get_reset_block_()); }

   /**
    * @brief Take the SPI module out of a reset state.
    */
   auto deassert_reset() noexcept -> void { unreset_block_num_wait_blocking(get_reset_block_()); }

   /**
    * @brief Gets the current baud rate.
    * @return The baud rate.
    */
   [[nodiscard]] auto baudrate() noexcept -> std::uint32_t
   {
      return baudrate(clock_get_hz(clk_peri));
   }

   /**
    * @brief Sets the baud rate.
    *
    * The actual baud rate confifured will be less than or equal to the requested baud rate.
    *
    * @return The actual configured baud rate.
    */
   auto set_baudrate(std::uint32_t baudrate) noexcept -> std::uint32_t
   {
      return BasicSpi<Address>::set_baudrate(baudrate, clock_get_hz(clk_peri));
   }

private:
   /**
    * @brief Gets the hardware reset block for the SPI instance.
    */
   [[nodiscard]] constexpr auto get_reset_block_() noexcept -> std::uint32_t
   {
      return static_cast<std::uint32_t>(
         BasicSpi<Address>::address() == SPI0_BASE ? RESET_SPI0 : RESET_SPI1);
   }
};

inline constinit auto spi_controller_0 = SpiController<SPI0_BASE>{};
inline constinit auto spi_controller_1 = SpiController<SPI1_BASE>{};

} // namespace picocpp
