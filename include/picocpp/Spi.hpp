/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/detail/ConstantArray.hpp"
#include "picocpp/register/alias.hpp"

#include "hardware/resets.h"
#include "hardware/spi.h"

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <ranges>

// Needs to go somewhere else.
#define PICOCPP_TIME_CRITICAL_SECTION(cls, name)              \
   [[gnu::section(".time_critical.picocpp_" #cls "_" #name)]]

namespace picocpp
{

template <typename T>
concept spi_data_frame =
   std::same_as<T, std::byte> ||
   (std::unsigned_integral<T> && !std::same_as<T, bool> && (sizeof(T) >= 1 || sizeof(T) <= 2));

template <typename R>
concept spi_data_range = std::ranges::random_access_range<R> && std::ranges::sized_range<R> &&
                         spi_data_frame<std::ranges::range_value_t<R>>;

template <typename... Args>
concept all_spi_data_range = (... && spi_data_range<Args>);

enum class SpiClockPolarity : std::uint8_t
{
   idle_low = 0,
   idle_high = 1,
};

enum class SpiClockPhase : std::uint8_t
{
   first_edge = 0,
   second_edge = 1,
};

struct SpiConfig
{
   static constexpr auto default_baud_rate = std::uint32_t{1'000'000};

   std::uint32_t baudrate_hz{default_baud_rate};
   SpiClockPolarity cpol{SpiClockPolarity::idle_low};
   SpiClockPhase cpha{SpiClockPhase::first_edge};
   std::uint8_t data_bits{8};
};

class SpiController
{
 public:
   static constexpr auto fifo_depth = 8;

   constexpr explicit SpiController(spi_inst_t* instance) : spi_hw_{*spi_get_hw(instance)} {}

   /**
    * @brief Initializes and configures the SPI module.
    * @detail This must be called once after boot.
    */
   auto init(SpiConfig const& config = {}) -> void;

   /**
    * @brief Reconfigure the SPI module with different settings.
    */
   auto configure(SpiConfig const& config) -> void;

   /**
    * @brief Disabled the SPI module and asserts its reset state.
    */
   auto clear() noexcept -> void;

   /**
    * @brief Enables the SPI module.
    * @detail Sets the SSE register bits to 1.
    */
   auto enable() noexcept -> void { set_register_bits(spi_hw_.get().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Disables the SPI module.
    * @details Sets the SSE register bits to 0.
    */
   auto disable() noexcept -> void { clear_register_bits(spi_hw_.get().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Checks if the SPI module is enabled.
    * @return True if enabled, false if disabled.
    */
   [[nodiscard]] auto enabled() noexcept -> bool
   {
      return static_cast<bool>(spi_hw_.get().cr1 & SPI_SSPCR1_SSE_BITS);
   }

   /**
    * @brief Enables RX and TX DMA.
    * @note This is enabled after init.
    */
   auto enable_dma() noexcept -> void
   {
      set_register_bits(spi_hw_.get().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Disables RX and TX DMA.
    * @note This is enabled after init.
    */
   auto disable_dma() noexcept -> void
   {
      clear_register_bits(spi_hw_.get().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Enables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   auto enable_loopback() noexcept -> void
   {
      set_register_bits(spi_hw_.get().cr1, SPI_SSPCR1_LBM_BITS);
   }

   /**
    * @brief Disables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   auto disable_loopback() noexcept -> void
   {
      clear_register_bits(spi_hw_.get().cr1, SPI_SSPCR1_LBM_BITS);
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
   [[nodiscard]] auto baudrate() noexcept -> std::uint32_t;

   /**
    * @brief Sets the data bits format.
    * @details This must be in the range [4, 16].
    * @param num_bits The number of bits per data frame.
    */
   auto set_data_bits(std::uint8_t num_bits) noexcept -> void;

   /**
    * @brief Sets clock polarity and phase.
    * @param cpol Clock polarity.
    * @param Clock phase.
    */
   auto set_clock(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void;

   /**
    * @brief Sets the baud rate.
    *
    * The actual baud rate confifured will be less than or equal to the requested baud rate.
    *
    * SPI baud rate bounds by clk_peri configuration
    *
    * Configuration                              | Min baud    | Max baud
    * -------------------------------------------|-------------|------------
    * RP2040 @ 125 MHz (datasheet-nominal,       |             |
    *   SDK default)                             | 1,922 Hz    | 62.5 MHz
    * RP2040 @ 133 MHz (also-documented figure)  | 2,045 Hz    | 66.5 MHz
    * RP2040 @ 200 MHz (officially certified     |             |
    *   overclock, requires >= 1.15V regulator)  | 3,075 Hz    | 100 MHz
    * RP2350 @ 150 MHz (nominal spec,            |             |
    *   SDK default)                             | 2,306 Hz    | 75 MHz
    *
    * @return The actual configured baud rate.
    */
   auto set_baudrate(std::uint32_t baudrate) noexcept -> std::uint32_t;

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
      return static_cast<bool>(spi_hw_.get().sr & SPI_SSPSR_BSY_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] auto tx_buffer_full() const noexcept -> bool
   {
      // SPI_SSPSR_TNF_BITS [RO]: Transmit FIFO Not Full.
      return not static_cast<bool>(spi_hw_.get().sr & SPI_SSPSR_TNF_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] auto tx_buffer_empty() const noexcept -> bool
   {
      // SPI_SSPSR_TFE_BITS [RO]: Transmit FIFO Empty.
      return static_cast<bool>(spi_hw_.get().sr & SPI_SSPSR_TFE_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] auto rx_buffer_full() const noexcept -> bool
   {
      // SPI_SSPSR_RFF_BITS [RO]: Receive FIFO Full.
      return static_cast<bool>(spi_hw_.get().sr & SPI_SSPSR_RFF_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] auto rx_buffer_empty() const noexcept -> bool
   {
      // SPI_SSPSR_RNE_BITS [RO]: Receiver FIFO Not Empty.
      return not static_cast<bool>(spi_hw_.get().sr & SPI_SSPSR_RNE_BITS);
   }

   /**
    * @brief Writes to the data register without any FIFO checks.
    * @param value The data frame to write.
    */
   template <spi_data_frame T>
   auto write(T value) noexcept -> void
   {
      spi_hw_.get().dr = to_register_(value);
   }

   /**
    * @brief Reads from the data register without any FIFO checks.
    * @return The data frame read from the register.
    */
   template <spi_data_frame T>
   auto read() noexcept -> T
   {
      return from_register_<T>(spi_hw_.get().dr);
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
    * @return An array containing the received data frames.
    */
   template <std::size_t N, std::ranges::input_range R>
   auto transfer(R&& tx_data) noexcept -> std::array<std::ranges::range_value_t<R>, N>
      requires spi_data_range<R>
   {
      assert(N == std::ranges::size(tx_data));

      auto rx_data = std::array<std::ranges::range_value_t<R>, N>{};
      transfer(tx_data, rx_data);
      return rx_data;
   }

   /**
    * @brief Simultaneously writes to and reads from the SPI device.
    * @param tx_data The data frames to write.
    * @param rx_data A buffer for the received data frames.
    * @note The size of tx_data must equal the size of rx_data.
    */
   template <std::ranges::input_range RI, std::ranges::range RO>
   auto transfer(RI&& tx_data, RO& rx_data) noexcept -> void
      requires all_spi_data_range<RI, RO>
   {
      assert(std::ranges::size(tx_data) == std::ranges::size(rx_data));

      auto tx_index = 0;
      auto rx_index = 0;
      while (rx_index < std::ranges::size(rx_data))
      {
         tx_index += rx_fifo_bounded_write_(tx_data, tx_index, rx_index) ? 1 : 0;
         rx_index += try_read(rx_data[rx_index]) ? 1 : 0;
      }
   }

   /**
    * @brief Write to the SPI device and discards received data.
    * @param tx_data The data frames to write.
    */
   template <std::ranges::input_range R>
   auto write(R&& tx_data) noexcept -> void
      requires spi_data_range<R>
   {
      using T = std::ranges::range_value_t<R>;
      auto rx_data = detail::ConstantArray<T>{std::ranges::size(tx_data)};
      transfer(tx_data, rx_data);
   }

   /**
    * @brief Read from the SPI device.
    * @param rx_data A buffer for the received data frames.
    * @param repeated_tx_data A TX data frame to repeatedly write.
    */
   template <std::ranges::range R>
   auto read(R& rx_data, std::ranges::range_value_t<R> repeated_tx_data = {}) noexcept -> void
      requires spi_data_range<R>
   {
      using T = std::ranges::range_value_t<R>;
      auto tx_data = detail::ConstantArray<T>{std::ranges::size(rx_data), repeated_tx_data};
      transfer(tx_data, rx_data);
   }

 private:
   [[nodiscard]] auto get_reset_block_() noexcept -> std::uint32_t
   {
      auto* hw_ptr = &spi_hw_.get();
      assert(hw_ptr == spi0_hw || hw_ptr == spi1_hw);
      return static_cast<std::uint32_t>(hw_ptr == spi0_hw ? RESET_SPI0 : RESET_SPI1);
   }

   /**
    * @brief Sets the data bits format.
    * @details This must be in the range [4, 16].
    * @param num_bits The number of bits per data frame.
    */
   auto set_data_bits_unsafe_(std::uint8_t num_bits) noexcept -> void;

   /**
    * @brief Sets clock polarity and phase.
    * @param cpol Clock polarity.
    * @param Clock phase.
    */
   auto set_clock_unsafe_(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void;

   /**
    * @brief Sets the baud rate.
    * @return The actual configured baud rate.
    */
   auto set_baudrate_unsafe_(std::uint32_t baudrate) noexcept -> std::uint32_t;

   /**
    * @brief Calculates clock dividers for the desired baud rate.
    *
    * The resulting baud rate will be less than or equal to the requested baud rate.
    *
    * @return A pair of clock dividers [prescale, scr].
    */
   auto calc_baudrate_dividers_(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
      -> std::pair<std::uint32_t, std::uint32_t>;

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
   [[nodiscard]] static auto from_register_(std::uint32_t reg) noexcept -> T
   {
      return static_cast<T>(reg);
   }

   /**
    * @brief Constrians writing to the TX FIFO so that the RX FIFO doesn't overflow.
    * @param tx_data Array of data frames to write.
    * @param tx_index The current index of the TX data.
    * @param rx_index The current index of the RX data.
    * @return True if a TX data frame was written, false if nothing was written.
    */
   template <std::ranges::input_range R>
   auto rx_fifo_bounded_write_(R&& tx_data, std::size_t tx_index, std::size_t rx_index) noexcept
      -> bool
      requires spi_data_range<R>
   {
      // Can write/transmit if there is data to send and we are not outpacing the RX FIFO to where
      // it can overflow.
      if (tx_index < std::ranges::size(tx_data) && tx_index < (fifo_depth + rx_index))
      {
         return try_write(tx_data[tx_index]);
      }
      return false;
   }

   std::reference_wrapper<spi_hw_t> spi_hw_;
};

} // namespace picocpp
