/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/clocks.hpp"
#include "ptl/register/address.hpp"
#include "ptl/resets/resets.hpp"
#include "ptl/spi/basic_spi.hpp"
#include "ptl/system.hpp"

#include <hardware/regs/intctrl.h>
#include <hardware/structs/spi.h>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <utility>

namespace ptl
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
 * @brief Checks if the SPI index is within the valid range.
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
concept valid_spi_index = std::cmp_less(Index, system::num_spis);

/**
 * @brief An SPI controller (master).
 *
 * Adds controller-only features, such as the baud rate, and the parts that need other blocks
 * (RESETS and clk_peri) to the register-level interface in BasicSpi.
 *
 * @code
 * constinit auto spi = ptl::Spi<0>{};
 *
 * spi.init();
 * spi.enable();
 * @endcode
 *
 * @tparam Index The SPI instance number (0 for SPI0, 1 for SPI1).
 */
template <std::size_t Index>
   requires valid_spi_index<Index>
class Spi : public BasicSpi<SpiHardwareAddress_v<Index>>
{
   // The register-level SPI interface this controller builds on.
   using BasicSpiType = BasicSpi<SpiHardwareAddress_v<Index>>;

   // The RESETS block bit for this SPI instance.
   using ResetsType = SpiReset<Index>;

   // prescale is CPSDVSR
   static constexpr auto PRESCALE_MIN = std::uint32_t{2};
   static constexpr auto PRESCALE_MAX = std::uint32_t{254};
   // postdiv is SCR + 1
   static constexpr auto SCR_MAX = std::uint32_t{255};
   static constexpr auto POSTDIV_MAX = SCR_MAX + 1;

public:
   /// The SPI's interrupt line, for ptl::Irq. Every interrupt source raises it.
   static constexpr auto irq = static_cast<std::uint32_t>(SPI0_IRQ + Index);
   static_assert(SPI1_IRQ == SPI0_IRQ + 1, "the SPI interrupt numbers must be consecutive");

   /**
    * @brief Initializes the SPI module as a controller and configures it.
    * @detail This must be called once after boot.
    */
   static auto init(SpiConfig const& config = {}) -> void
   {
      ResetsType::restart();
      // Controller is the reset default, but set it so init does not depend on that.
      BasicSpiType::set_mode(SpiMode::controller);
      configure(config);
      BasicSpiType::enable_dma();
   }

   /**
    * @brief Reconfigure the SPI module with different settings.
    */
   static auto configure(SpiConfig const& config) -> void
   {
      set_baudrate(config.baudrate_hz);
      BasicSpiType::set_clock(config.cpol, config.cpha);
      BasicSpiType::set_data_bits(config.data_bits);
   }

   /**
    * @brief Disabled the SPI module and asserts its reset state.
    */
   static auto clear() noexcept -> void
   {
      BasicSpiType::disable();
      BasicSpiType::disable_dma();
      ResetsType::hold();
   }

   /**
    * @brief Gets the current baud rate.
    * @return The baud rate.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      auto prescale = hw().cpsr;
      auto scr = (hw().cr0 & SPI_SSPCR0_SCR_BITS) >> SPI_SSPCR0_SCR_LSB;
      return calc_baudrate_(clock_frequency_(), prescale, scr);
   }

   /**
    * @brief Sets the baud rate.
    *
    * The actual baud rate confifured will be less than or equal to the requested baud rate.
    *
    * @return The actual configured baud rate.
    */
   static auto set_baudrate(std::uint32_t baudrate) noexcept -> std::uint32_t
   {
      const auto clock_freq = clock_frequency_();
      auto [prescale, scr] = calc_baudrate_dividers_(baudrate, clock_freq);

      hw().cpsr = prescale;
      write_register_masked(hw().cr0, scr << SPI_SSPCR0_SCR_LSB, SPI_SSPCR0_SCR_BITS);

      return calc_baudrate_(clock_freq, prescale, scr);
   }

private:
   /**
    * @brief Gets the frequency of clk_peri, which clocks the SPI block.
    *
    * The SDK runs clk_peri from the crystal and PLLs, so its frequency is always known. It is
    * unknown only if something switched it to the ROSC or a GPIN pin.
    */
   [[nodiscard]] static auto clock_frequency_() noexcept -> std::uint32_t
   {
      const auto hz = Clocks::frequency(ClockGenerator::peri);
      assert(hz.has_value());
      return hz.value_or(0);
   }

   [[nodiscard]] static auto hw() noexcept -> spi_hw_t& { return BasicSpiType::hw(); }

   [[nodiscard]] static constexpr auto
   calc_baudrate_(std::uint32_t clock_freq, std::uint32_t prescale, std::uint32_t scr) noexcept
      -> std::uint32_t
   {
      return clock_freq / (prescale * (1 + scr));
   }

   /**
    * @brief Calculates clock dividers for the desired baud rate.
    *
    * The resulting baud rate will be less than or equal to the requested baud rate.
    *
    * @return A pair of clock dividers [prescale, scr].
    */
   [[nodiscard]] static auto
   calc_baudrate_dividers_(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
      -> std::pair<std::uint32_t, std::uint32_t>
   {
      assert(
         (baudrate >= clock_freq / (PRESCALE_MAX * POSTDIV_MAX)) && (baudrate <= clock_freq / 2u));

      auto clock_freq_64 = static_cast<std::uint64_t>(clock_freq);
      auto baud_rate_64 = static_cast<std::uint64_t>(baudrate);

      // Calculate the prescale.
      auto prescale = static_cast<std::uint32_t>(clock_freq_64 / (POSTDIV_MAX * baud_rate_64) + 1);
      prescale += prescale & 1; // Make p even if it is odd.
      prescale = std::clamp(prescale, PRESCALE_MIN, PRESCALE_MAX);

      // Calculate SCR.
      auto scr = static_cast<std::uint32_t>(clock_freq_64 / ((baud_rate_64 + 1) * prescale));
      scr = std::min(scr, SCR_MAX);

      return {prescale, scr};
   }
};

/// Aliases for each Spi instance.
using Spi0 = Spi<0>;
using Spi1 = Spi<1>;

} // namespace ptl
