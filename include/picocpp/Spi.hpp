/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/iterator/null_inserter.hpp"
#include "picocpp/register/alias.hpp"

#include "hardware/clocks.h"
#include "hardware/resets.h"
#include "hardware/spi.h"

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <hardware/structs/spi.h>
#include <optional>
#include <ranges>

// Needs to go somewhere else.
#define PICOCPP_TIME_CRITICAL_SECTION(cls, name)              \
   [[gnu::section(".time_critical.picocpp_" #cls "_" #name)]]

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
 * @brief Data types supported by SPI.
 * @detail Supports unsigned 8bit and 16bit integers and std::byte.
 */
template <typename T>
concept spi_data_frame =
   std::same_as<T, std::byte> ||
   (std::unsigned_integral<T> && !std::same_as<T, bool> && (sizeof(T) >= 1 || sizeof(T) <= 2));

/**
 * @brief A rnage of @c spi_data_frame types.
 */
template <typename R>
concept spi_data_range = std::ranges::range<R> && spi_data_frame<std::ranges::range_value_t<R>>;

/**
 * @brief High/low idle state of the clock.
 */
enum class SpiClockPolarity : std::uint8_t
{
   idle_low = 0,
   idle_high = 1,
};

/**
 * @brief Capture data on first or second clock edge.
 */
enum class SpiClockPhase : std::uint8_t
{
   first_edge = 0,
   second_edge = 1,
};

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
class SpiController
{
 public:
   static constexpr auto fifo_depth = 8;

   /**
    * @brief Construct from a SPI hardware index.
    * @param index The SPI index (eiher 0 or 1)
    */
   constexpr explicit SpiController(std::size_t index) : address_{hardware_address(index)} {}

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The SPI register struct.
    */
   [[nodiscard]] auto get_hw() const noexcept -> spi_hw_t&
   {
      return *reinterpret_cast<spi_hw_t*>(address_);
   }

   /**
    * @brief Initializes and configures the SPI module.
    * @detail This must be called once after boot.
    */
   auto init(SpiConfig const& config = {}) -> void
   {
      assert_reset();
      deassert_reset();
      configure(config);
      enable_dma();
   }

   /**
    * @brief Reconfigure the SPI module with different settings.
    */
   auto configure(SpiConfig const& config) -> void
   {
      set_baudrate(config.baudrate_hz);
      set_clock(config.cpol, config.cpha);
      set_data_bits(config.data_bits);
   }

   /**
    * @brief Disabled the SPI module and asserts its reset state.
    */
   auto clear() noexcept -> void
   {
      disable();
      disable_dma();
      assert_reset();
   }

   /**
    * @brief Enables the SPI module.
    * @detail Sets the SSE register bits to 1.
    */
   auto enable() noexcept -> void { set_register_bits(get_hw().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Disables the SPI module.
    * @details Sets the SSE register bits to 0.
    */
   auto disable() noexcept -> void { clear_register_bits(get_hw().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Checks if the SPI module is enabled.
    * @return True if enabled, false if disabled.
    */
   [[nodiscard]] auto enabled() noexcept -> bool
   {
      return static_cast<bool>(get_hw().cr1 & SPI_SSPCR1_SSE_BITS);
   }

   /**
    * @brief Enables RX and TX DMA.
    * @note This is enabled after init.
    */
   auto enable_dma() noexcept -> void
   {
      set_register_bits(get_hw().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Disables RX and TX DMA.
    * @note This is enabled after init.
    */
   auto disable_dma() noexcept -> void
   {
      clear_register_bits(get_hw().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Enables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   auto enable_loopback() noexcept -> void { set_register_bits(get_hw().cr1, SPI_SSPCR1_LBM_BITS); }

   /**
    * @brief Disables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   auto disable_loopback() noexcept -> void
   {
      clear_register_bits(get_hw().cr1, SPI_SSPCR1_LBM_BITS);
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
      auto clock_freq = clock_get_hz(clk_peri);
      auto prescale = get_hw().cpsr;
      auto scr = (get_hw().cr1 & SPI_SSPCR0_SCR_BITS) >> SPI_SSPCR0_SCR_LSB;
      return calc_baudrate(clock_freq, prescale, scr);
   }

   /**
    * @brief Sets the data bits format.
    * @details This must be in the range [4, 16].
    * @param num_bits The number of bits per data frame.
    */
   auto set_data_bits(std::uint8_t num_bits) noexcept -> void
   {
      assert(num_bits >= 4 && num_bits <= 16);
      write_register_masked(get_hw().cr0, num_bits - 1, SPI_SSPCR0_DSS_BITS);
   }

   /**
    * @brief Sets clock polarity and phase.
    * @param cpol Clock polarity.
    * @param Clock phase.
    */
   auto set_clock(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void
   {
      auto cpol_val = std::to_underlying(cpol) << SPI_SSPCR0_SPO_LSB;
      auto cpha_val = std::to_underlying(cpha) << SPI_SSPCR0_SPH_LSB;
      write_register_masked(
         get_hw().cr0, cpol_val | cpha_val, SPI_SSPCR0_SPO_BITS | SPI_SSPCR0_SPH_BITS);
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
      auto clock_freq = clock_get_hz(clk_peri);
      auto [prescale, scr] = calc_baudrate_dividers_(baudrate, clock_freq);

      get_hw().cpsr = prescale;
      write_register_masked(get_hw().cr0, scr << SPI_SSPCR0_SCR_LSB, SPI_SSPCR0_SCR_BITS);

      return calc_baudrate(clock_freq, prescale, scr);
   }

   /**
    * @brief Checks if the SPI hardware is busy.
    *
    * The SPI hardware is busy under the following conditions
    * - Currently transmissing a frame
    * - Currently receiving a frame
    * - The transmit FIFO is not empty.
    *
    * @return True if busy, false otherwise.
    */
   [[nodiscard]] auto busy() const noexcept -> bool
   {
      return static_cast<bool>(get_hw().sr & SPI_SSPSR_BSY_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] auto tx_buffer_full() const noexcept -> bool
   {
      // SPI_SSPSR_TNF_BITS [RO]: Transmit FIFO Not Full.
      return not static_cast<bool>(get_hw().sr & SPI_SSPSR_TNF_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] auto tx_buffer_empty() const noexcept -> bool
   {
      // SPI_SSPSR_TFE_BITS [RO]: Transmit FIFO Empty.
      return static_cast<bool>(get_hw().sr & SPI_SSPSR_TFE_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] auto rx_buffer_full() const noexcept -> bool
   {
      // SPI_SSPSR_RFF_BITS [RO]: Receive FIFO Full.
      return static_cast<bool>(get_hw().sr & SPI_SSPSR_RFF_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] auto rx_buffer_empty() const noexcept -> bool
   {
      // SPI_SSPSR_RNE_BITS [RO]: Receiver FIFO Not Empty.
      return not static_cast<bool>(get_hw().sr & SPI_SSPSR_RNE_BITS);
   }

   /**
    * @brief Writes to the data register without any FIFO checks.
    * @param value The data frame to write.
    */
   template <spi_data_frame T>
   auto write(T value) noexcept -> void
   {
      get_hw().dr = to_register_(value);
   }

   /**
    * @brief Reads from the data register without any FIFO checks.
    * @return The data frame read from the register.
    */
   template <spi_data_frame T>
   auto read() noexcept -> T
   {
      return from_register_<T>(get_hw().dr);
   }

   /**
    * @brief Attempts to write a data frame to the TX FIFO.
    *
    * Writes the data frame to the TX FIFO if the TX FIFO is not full.
    *
    * @param value The data frame to write.
    * @return True if the TX FIFO is not full, otherwise false.
    */
   template <spi_data_frame T>
   auto try_write(T value) noexcept -> bool
   {
      if (not tx_buffer_full())
      {
         write(value);
         return true;
      }
      return false;
   }

   /**
    * @brief Attempts to read a data frame from the TX FIFO.
    *
    * Reads the data frame from the RX FIFO if the RX FIFO is not empty.
    *
    * @param out Out param for the data frame.
    * @return True if the RX FIFO is not empty, otherwise false.
    */
   template <spi_data_frame T>
   [[nodiscard]] auto try_read(T& out) noexcept -> bool
   {
      if (not rx_buffer_empty())
      {
         out = read<T>();
         return true;
      }
      return false;
   }

   /**
    * @brief Attempts to read a data frame from the TX FIFO.
    *
    * Reads the data frame from the RX FIFO if the RX FIFO is not empty.
    *
    * @return If the RX FIFO is not empty, an optional containing the data frame. Otherwise nullopt.
    */
   template <spi_data_frame T>
   [[nodiscard]] auto try_read() noexcept -> std::optional<T>
   {
      if (not rx_buffer_empty())
      {
         return read<T>();
      }
      return {};
   }

   /**
    * @brief Simultaneously writes to and reads from the SPI device.
    * @param tx_data The data frames to write.
    * @param rx_out_itr An output iterator to wwrite the received data frames to.
    * @return The RX iterator after writing all received data frames to it.
    * @note The size of tx_data must equal the size of rx_data.
    */
   template <std::ranges::input_range R, std::weakly_incrementable O>
   auto transfer(R&& tx_data, O rx_out_it) noexcept -> O
      requires spi_data_range<R> && std::indirectly_writable<O, std::ranges::range_value_t<R>>
   {
      auto tx_it = std::ranges::begin(tx_data);
      auto tx_end = std::ranges::end(tx_data);

      // Words written but not yet read back. Bounding this by the FIFO depth is what keeps the
      // RX FIFO from overflowing while we outpace the bus.
      auto in_flight = 0;

      // Drive the bus until everything is sent and nothing is still outstanding.
      while (tx_it != tx_end || in_flight > 0)
      {
         if (tx_it != tx_end && in_flight < fifo_depth && try_write(*tx_it))
         {
            ++tx_it;
            ++in_flight;
         }

         if (auto word = try_read<std::ranges::range_value_t<R>>())
         {
            *rx_out_it = *word;
            ++rx_out_it;
            --in_flight;
         }
      }

      return rx_out_it;
   }

   /**
    * @brief Simultaneously writes to and reads from the SPI device.
    * @param tx_data The data frames to write.
    * @return An array containing the received data frames.
    */
   template <std::size_t N, std::ranges::input_range R>
   auto transfer_n(R&& tx_data) noexcept -> std::array<std::ranges::range_value_t<R>, N>
      requires spi_data_range<R> && std::ranges::sized_range<R>
   {
      auto rx_data = std::array<std::ranges::range_value_t<R>, N>{};
      transfer(tx_data | std::views::take(N), rx_data.begin());
      return rx_data;
   }

   /**
    * @brief Write to the SPI device and discards received data.
    * @param tx_data The data frames to write.
    */
   template <std::ranges::input_range R>
   auto write(R&& tx_data) noexcept -> void
      requires spi_data_range<R>
   {
      transfer(tx_data, null_inserter);
   }

   /**
    * @brief Read from the SPI device.
    * @param rx_data A buffer for the received data frames.
    * @param repeated_tx_data A TX data frame to repeatedly write.
    */
   template <std::ranges::sized_range R>
   auto read(R&& rx_data, std::ranges::range_value_t<R> repeated_tx_data) noexcept -> void
      requires spi_data_range<R> && std::ranges::output_range<R, std::ranges::range_value_t<R>>
   {
      transfer(
         std::views::repeat(repeated_tx_data, std::ranges::size(rx_data)),
         std::ranges::begin(rx_data));
   }

   /**
    * @brief Read N data frames from the SPI device.
    * @param repeated_tx_data A TX data frame to repeatedly write.
    * @return An array of the RX data.
    * @note The type for the data read is deduced from @p repeated_tx_data, so, for example, you
    * must pass std::uint8_t{0xFF} to read 8-bit data frames.
    */
   template <std::size_t N, spi_data_frame T>
   auto read_n(T repeated_tx_data) noexcept -> std::array<T, N>
   {
      auto result = std::array<T, N>{};
      transfer(std::views::repeat(repeated_tx_data, N), std::ranges::begin(result));
      return result;
   }

 private:
   [[nodiscard]] static constexpr auto
   calc_baudrate(std::uint32_t clock_freq, std::uint32_t prescale, std::uint32_t scr) noexcept
      -> std::uint32_t
   {
      return clock_freq / (prescale * (1 + scr));
   }
   /**
    * @brief Gets the register address for SPI0 or SPI1.
    * @param index The SPI index (0 or 1)
    * @return The SPI register address.
    */
   [[nodiscard]] static constexpr auto hardware_address(std::size_t index) noexcept -> std::uint32_t
   {
      assert(index == 0 || index == 1);
      return index == 0 ? SPI0_BASE : SPI1_BASE;
   }

   /**
    * @brief Gets the hardware reset block for the SPI instance.
    */
   [[nodiscard]] constexpr auto get_reset_block_() noexcept -> std::uint32_t
   {
      assert(address_ == SPI0_BASE || address_ == SPI1_BASE);
      return static_cast<std::uint32_t>(address_ == SPI0_BASE ? RESET_SPI0 : RESET_SPI1);
   }

   /**
    * @brief Converts a data frame to a register value.
    * @param value The data frame value.s
    * @return The register value.
    */
   template <spi_data_frame T>
   [[nodiscard]] static constexpr auto to_register_(T value) noexcept -> std::uint32_t
   {
      if constexpr (std::same_as<T, std::byte>)
      {
         return std::to_integer<std::uint32_t>(value);
      }
      return static_cast<std::uint32_t>(value);
   }

   /**
    * @brief Converts a register value to a data frame.
    * @param reg The register value.
    * @return The data frame.
    */
   template <spi_data_frame T>
   [[nodiscard]] static constexpr auto from_register_(std::uint32_t reg) noexcept -> T
   {
      return static_cast<T>(reg);
   }

   /**
    * @brief Calculates clock dividers for the desired baud rate.
    *
    * The resulting baud rate will be less than or equal to the requested baud rate.
    *
    * @return A pair of clock dividers [prescale, scr].
    */
   [[nodiscard]] auto
   calc_baudrate_dividers_(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
      -> std::pair<std::uint32_t, std::uint32_t>;

   std::uint32_t address_;
};

inline constinit auto spi0_controller = SpiController{0};
inline constinit auto spi1_controller = SpiController{1};

} // namespace picocpp
