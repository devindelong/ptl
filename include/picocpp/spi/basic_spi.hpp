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
#include "picocpp/register/atomic.hpp"

#include <hardware/clocks.h>
#include <hardware/resets.h>
#include <hardware/structs/spi.h>

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>

namespace picocpp
{

/**
 * @brief Data types supported by SPI.
 * @detail Supports unsigned 8bit and 16bit integers and std::byte.
 */
template <typename T>
concept spi_data_frame =
   std::same_as<T, std::byte> ||
   (std::unsigned_integral<T> && !std::same_as<T, bool> && (sizeof(T) == 1 || sizeof(T) == 2));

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

enum class SpiMode : std::uint8_t
{
   controller, // Master
   peripheral  // Slave
};

/**
 * @brief A C++ interface to the SPI hardware module.
 */
template <std::uintptr_t Address>
class BasicSpi
{
   // prescale is CPSDVSR
   static constexpr auto PRESCALE_MIN = std::uint32_t{2};
   static constexpr auto PRESCALE_MAX = std::uint32_t{254};
   // postdiv is SCR + 1
   static constexpr auto SCR_MAX = std::uint32_t{255};
   static constexpr auto POSTDIV_MAX = SCR_MAX + 1;

public:
   static constexpr auto fifo_depth = 8;

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The SPI register struct.
    */
   [[nodiscard]] static auto hw() noexcept -> spi_hw_t&
   {
      return *reinterpret_cast<spi_hw_t*>(Address);
   }

   [[nodiscard]] static auto address() noexcept -> std::uint32_t { return Address; }

   /**
    * @brief Configures the SPI mode (master/controller, slave/peripheral)
    */
   static auto set_mode(SpiMode mode) noexcept -> void
   {
      switch (mode)
      {
      case SpiMode::peripheral: // peripheral/slave is 1
         return atomic_register_set(hw().cr1, SPI_SSPCR1_MS_BITS);
      case SpiMode::controller: // controller/master is 0
         return atomic_register_clear(hw().cr1, SPI_SSPCR1_MS_BITS);
      }

      std::unreachable();
   }

   /**
    * @brief Enables the SPI module.
    * @detail Sets the SSE register bits to 1.
    */
   static auto enable() noexcept -> void { atomic_register_set(hw().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Disables the SPI module.
    * @details Sets the SSE register bits to 0.
    */
   static auto disable() noexcept -> void { atomic_register_clear(hw().cr1, SPI_SSPCR1_SSE_BITS); }

   /**
    * @brief Checks if the SPI module is enabled.
    * @return True if enabled, false if disabled.
    */
   [[nodiscard]] static auto enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr1 & SPI_SSPCR1_SSE_BITS);
   }

   /**
    * @brief Enables RX and TX DMA.
    * @note This is enabled after init.
    */
   static auto enable_dma() noexcept -> void
   {
      atomic_register_set(hw().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Disables RX and TX DMA.
    * @note This is enabled after init.
    */
   static auto disable_dma() noexcept -> void
   {
      atomic_register_clear(hw().dmacr, SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Enables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   static auto enable_loopback() noexcept -> void
   {
      atomic_register_set(hw().cr1, SPI_SSPCR1_LBM_BITS);
   }

   /**
    * @brief Disables loopback mode.
    * @detail Loopback mode connects the utput of transmit serial shifter to input of receive serial
    * shifter internally.
    */
   static auto disable_loopback() noexcept -> void
   {
      atomic_register_clear(hw().cr1, SPI_SSPCR1_LBM_BITS);
   }

   /**
    * @brief Gets the current baud rate.
    * @return The baud rate.
    */
   [[nodiscard]] static auto baudrate(std::uint32_t clock_freq) noexcept -> std::uint32_t
   {
      auto prescale = hw().cpsr;
      auto scr = (hw().cr0 & SPI_SSPCR0_SCR_BITS) >> SPI_SSPCR0_SCR_LSB;
      return calc_baudrate(clock_freq, prescale, scr);
   }

   /**
    * @brief Sets the data bits format.
    * @details This must be in the range [4, 16].
    * @param num_bits The number of bits per data frame.
    */
   static auto set_data_bits(std::uint8_t num_bits) noexcept -> void
   {
      assert(num_bits >= 4 && num_bits <= 16);
      write_register_masked(hw().cr0, num_bits - 1, SPI_SSPCR0_DSS_BITS);
   }

   /**
    * @brief Sets clock polarity and phase.
    * @param cpol Clock polarity.
    * @param Clock phase.
    */
   static auto set_clock(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void
   {
      auto cpol_val = std::to_underlying(cpol) << SPI_SSPCR0_SPO_LSB;
      auto cpha_val = std::to_underlying(cpha) << SPI_SSPCR0_SPH_LSB;
      write_register_masked(
         hw().cr0, cpol_val | cpha_val, SPI_SSPCR0_SPO_BITS | SPI_SSPCR0_SPH_BITS);
   }

   /**
    * @brief Sets the baud rate.
    *
    * The actual baud rate confifured will be less than or equal to the requested baud rate.
    *
    * @return The actual configured baud rate.
    */
   static auto set_baudrate(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
      -> std::uint32_t
   {
      auto [prescale, scr] = calc_baudrate_dividers_(baudrate, clock_freq);

      hw().cpsr = prescale;
      write_register_masked(hw().cr0, scr << SPI_SSPCR0_SCR_LSB, SPI_SSPCR0_SCR_BITS);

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
   [[nodiscard]] static auto busy() noexcept -> bool
   {
      return static_cast<bool>(hw().sr & SPI_SSPSR_BSY_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] static auto transmit_buffer_full() noexcept -> bool
   {
      // SPI_SSPSR_TNF_BITS [RO]: Transmit FIFO Not Full.
      return not static_cast<bool>(hw().sr & SPI_SSPSR_TNF_BITS);
   }

   /**
    * @brief Check if the transmit FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] static auto transmit_buffer_empty() noexcept -> bool
   {
      // SPI_SSPSR_TFE_BITS [RO]: Transmit FIFO Empty.
      return static_cast<bool>(hw().sr & SPI_SSPSR_TFE_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is full.
    * @return True if full, false otherwise.
    */
   [[nodiscard]] static auto receive_buffer_full() noexcept -> bool
   {
      // SPI_SSPSR_RFF_BITS [RO]: Receive FIFO Full.
      return static_cast<bool>(hw().sr & SPI_SSPSR_RFF_BITS);
   }

   /**
    * @brief Check if the receive FIFO/buffer is empty.
    * @return True if empty, false otherwise.
    */
   [[nodiscard]] static auto receive_buffer_empty() noexcept -> bool
   {
      // SPI_SSPSR_RNE_BITS [RO]: Receiver FIFO Not Empty.
      return not static_cast<bool>(hw().sr & SPI_SSPSR_RNE_BITS);
   }

   /**
    * @brief Writes to the data register without any FIFO checks.
    * @param value The data frame to write.
    */
   template <spi_data_frame T>
   static auto write_raw(T value) noexcept -> void
   {
      hw().dr = to_register_(value);
   }

   /**
    * @brief Reads from the data register without any FIFO checks.
    * @return The data frame read from the register.
    */
   template <spi_data_frame T>
   static auto read_raw() noexcept -> T
   {
      return from_register_<T>(hw().dr);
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
   static auto try_write(T value) noexcept -> bool
   {
      if (not transmit_buffer_full())
      {
         write_raw(value);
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
   [[nodiscard]] static auto try_read(T& out) noexcept -> bool
   {
      if (not receive_buffer_empty())
      {
         out = read_raw<T>();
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
   [[nodiscard]] static auto try_read() noexcept -> std::optional<T>
   {
      if (not receive_buffer_empty())
      {
         return read_raw<T>();
      }
      return {};
   }

   /**
    * @brief Transfers a single data frame.
    * @param tx_value The dataframe to transmit.
    * @param rx_value The dataframe to receive.
    */
   template <spi_data_frame T>
   static auto transfer(T tx_value, T& rx_value) noexcept -> void
   {
      while (not try_write(tx_value))
         ;
      while (not try_read(rx_value))
         ;
   }

   /**
    * @brief Transfers a single data frame.
    * @param tx_value The dataframe to transmit.
    * @return The received dataframe.
    */
   template <spi_data_frame T>
   [[nodiscard]] static auto transfer(T tx_value) noexcept -> T
   {
      auto rx_value = T{};
      transfer(tx_value, rx_value);
      return rx_value;
   }

   /**
    * @brief Writes a single data frame.
    * @param value The dataframe to transmit.
    */
   template <spi_data_frame T>
   static auto write(T value) noexcept -> void
   {
      std::ignore = transfer(value);
   }

   /**
    * @brief Reads a single data frame.
    * @param dummy_tx_value The dummy dataframe to transmit in order to receive.
    * @return The received dataframe.
    */
   template <spi_data_frame T>
   [[nodiscard]] static auto read(T dummy_tx_value) noexcept -> T
   {
      return transfer(dummy_tx_value);
   }

   /**
    * @brief Simultaneously writes to and reads from the SPI device.
    * @param tx_data The data frames to write.
    * @param rx_out_itr An output iterator to wwrite the received data frames to.
    * @return The RX iterator after writing all received data frames to it.
    * @note The size of tx_data must equal the size of rx_data.
    */
   template <std::ranges::input_range R, std::weakly_incrementable O>
   static auto transfer(R&& tx_data, O rx_out_it) noexcept -> O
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
   static auto transfer_n(R&& tx_data) noexcept -> std::array<std::ranges::range_value_t<R>, N>
      requires spi_data_range<R>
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
   static auto write(R&& tx_data) noexcept -> void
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
   static auto read(R&& rx_data, std::ranges::range_value_t<R> repeated_tx_data) noexcept -> void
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
   static auto read_n(T repeated_tx_data) noexcept -> std::array<T, N>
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

} // namespace picocpp
