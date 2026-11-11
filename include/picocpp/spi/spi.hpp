/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/resets/resets.hpp"
#include "picocpp/spi/basic_spi.hpp"
#include "picocpp/system.hpp"

#include <hardware/clocks.h>
#include <hardware/regs/addressmap.h>
#include <hardware/structs/spi.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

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
 * @brief The type used for SPI instance numbers.
 */
using SpiIndex = std::uint32_t;

/**
 * @brief Checks if the SPI index is within the valid range.
 * @tparam Index The SPI instance number.
 */
template <SpiIndex Index>
concept valid_spi_index = std::cmp_less(Index, system::num_spis);

namespace detail
{
/**
 * @brief Gets the register block base address of an SPI instance.
 *
 * Only SPI0 and SPI1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The SPI instance number.
 */
template <SpiIndex Index>
struct spi_address;

template <>
struct spi_address<0> : std::integral_constant<std::uintptr_t, SPI0_BASE>
{
};

template <>
struct spi_address<1> : std::integral_constant<std::uintptr_t, SPI1_BASE>
{
};

/**
 * @brief The register block base address of an SPI instance.
 * @tparam Index The SPI instance number.
 */
template <SpiIndex Index>
inline constexpr auto spi_address_v = spi_address<Index>::value;

/**
 * @brief Gets the RESETS block bit of an SPI instance.
 *
 * Only SPI0 and SPI1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The SPI instance number.
 */
template <SpiIndex Index>
struct spi_reset_block;

template <>
struct spi_reset_block<0> : std::integral_constant<ResetBlock, ResetBlock::spi0>
{
};

template <>
struct spi_reset_block<1> : std::integral_constant<ResetBlock, ResetBlock::spi1>
{
};

/**
 * @brief The RESETS block bit of an SPI instance.
 * @tparam Index The SPI instance number.
 */
template <SpiIndex Index>
inline constexpr auto spi_reset_block_v = spi_reset_block<Index>::value;
} // namespace detail

/**
 * @brief A C++ interface to the SPI hardware module.
 *
 * @code
 * constinit auto spi = picocpp::Spi<0>{};
 *
 * spi.init();
 * spi.enable();
 * @endcode
 *
 * @tparam Index The SPI instance number (0 for SPI0, 1 for SPI1).
 */
template <SpiIndex Index>
   requires valid_spi_index<Index>
class Spi : public BasicSpi<detail::spi_address_v<Index>>
{
   // The register-level SPI interface this controller builds on.
   using basic_spi_type = BasicSpi<detail::spi_address_v<Index>>;

   // The RESETS block bit for this SPI instance.
   using resets_type = Resets<detail::spi_reset_block_v<Index>>;

public:
   /**
    * @brief Initializes and configures the SPI module.
    * @detail This must be called once after boot.
    */
   static auto init(SpiConfig const& config = {}) -> void
   {
      resets_type::restart();
      configure(config);
      basic_spi_type::enable_dma();
   }

   /**
    * @brief Reconfigure the SPI module with different settings.
    */
   static auto configure(SpiConfig const& config) -> void
   {
      set_baudrate(config.baudrate_hz);
      basic_spi_type::set_clock(config.cpol, config.cpha);
      basic_spi_type::set_data_bits(config.data_bits);
   }

   /**
    * @brief Disabled the SPI module and asserts its reset state.
    */
   static auto clear() noexcept -> void
   {
      basic_spi_type::disable();
      basic_spi_type::disable_dma();
      resets_type::hold();
   }

   /**
    * @brief Gets the current baud rate.
    * @return The baud rate.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      return basic_spi_type::baudrate(clock_get_hz(clk_peri));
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
      return basic_spi_type::set_baudrate(baudrate, clock_get_hz(clk_peri));
   }
};

} // namespace picocpp
