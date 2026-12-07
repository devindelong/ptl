/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/iterator/null_inserter.hpp"
#include "ptl/register/address.hpp"
#include "ptl/register/atomic.hpp"
#include "ptl/spi/spi_enums.hpp"

#include <hardware/structs/spi.h>

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <utility>

namespace ptl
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
 * @brief Register-level interface to an SPI (PL022) block.
 *
 * All members are static. This holds the pieces shared by controller and peripheral modes, and
 * touches only the SPI registers. Transfers live here because the PL022 moves data the same way in
 * both modes. Anything controller-only, or that needs another block such as RESETS or the clocks,
 * belongs in a derived class such as Spi.
 *
 * @tparam Address The base address of the SPI register block.
 */
template <std::uintptr_t Address>
class BasicSpi
{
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

   /**
    * @brief Gets the base address of the SPI register block.
    * @return The base address.
    */
   [[nodiscard]] static consteval auto hardware_address() noexcept -> std::uint32_t
   {
      return Address;
   }

   /**
    * @brief Configures the SPI mode (master/controller, slave/peripheral)
    *
    * The module must be disabled; the hardware only allows MS to change while SSE is 0.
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
    * @brief Gets the SPI mode (master/controller, slave/peripheral).
    * @return SpiMode::peripheral if the MS bit is set, otherwise SpiMode::controller.
    */
   [[nodiscard]] static auto mode() noexcept -> SpiMode
   {
      return (hw().cr1 & SPI_SSPCR1_MS_BITS) ? SpiMode::peripheral : SpiMode::controller;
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
    * @brief Checks whether RX and TX DMA are enabled.
    * @return True if both the TXDMAE and RXDMAE bits are set.
    */
   [[nodiscard]] static auto dma_enabled() noexcept -> bool
   {
      constexpr auto mask = SPI_SSPDMACR_TXDMAE_BITS | SPI_SSPDMACR_RXDMAE_BITS;
      return (hw().dmacr & mask) == mask;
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
    * @brief Checks whether loopback mode is enabled.
    * @return True if the LBM (loopback mode) bit is set.
    */
   [[nodiscard]] static auto loopback_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr1 & SPI_SSPCR1_LBM_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Interrupts
   //
   // The four sources are ORed into the SPI's interrupt line, Spi::irq. Install a handler on
   // that line with ptl::Irq, then enable the sources here.
   //
   // receive and transmit are levels, not events: they stay raised for as long as the FIFO is
   // past its halfway mark, and clear themselves once the handler reads or fills it. transmit is
   // raised whenever the TX FIFO is half empty or less, which includes when it is idle, so
   // enable it only while there is data to send and disable it once the last data is queued, or
   // the handler runs over and over.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Lets interrupt sources raise the SPI's interrupt line. Off at reset.
    * @param sources The sources to enable. Others keep their state.
    */
   static auto enable_interrupts(SpiInterrupt sources) noexcept -> void
   {
      atomic_register_set(hw().imsc, std::to_underlying(sources));
   }

   /**
    * @brief Stops interrupt sources from raising the SPI's interrupt line.
    * @param sources The sources to disable. Others keep their state.
    */
   static auto disable_interrupts(SpiInterrupt sources) noexcept -> void
   {
      atomic_register_clear(hw().imsc, std::to_underlying(sources));
   }

   /**
    * @brief Gets the enabled interrupt sources.
    * @return The sources set in IMSC.
    */
   [[nodiscard]] static auto enabled_interrupts() noexcept -> SpiInterrupt
   {
      return static_cast<SpiInterrupt>(hw().imsc & std::to_underlying(SpiInterrupt::all));
   }

   /**
    * @brief Gets the enabled sources that are raised now, which are what is raising the line.
    * @return The sources set in MIS.
    */
   [[nodiscard]] static auto pending_interrupts() noexcept -> SpiInterrupt
   {
      return static_cast<SpiInterrupt>(hw().mis & std::to_underlying(SpiInterrupt::all));
   }

   /**
    * @brief Clears the receive_timeout and receive_overrun interrupts.
    *
    * receive and transmit cannot be cleared this way, so they are ignored: they clear themselves
    * once the FIFO is read or filled past its halfway mark.
    *
    * @param sources The sources to clear.
    */
   static auto clear_interrupts(SpiInterrupt sources) noexcept -> void
   {
      constexpr auto clearable = SpiInterrupt::receive_timeout | SpiInterrupt::receive_overrun;
      hw().icr = std::to_underlying(sources & clearable);
   }

   /**
    * @brief Lets the module drive its data output (TX) line in peripheral mode.
    *
    * Clears the SOD (slave-mode output disable) bit. This is the reset state. Has no effect in
    * controller mode.
    */
   static auto enable_output() noexcept -> void
   {
      atomic_register_clear(hw().cr1, SPI_SSPCR1_SOD_BITS);
   }

   /**
    * @brief Stops the module from driving its data output (TX) line in peripheral mode.
    *
    * Sets the SOD (slave-mode output disable) bit. Use this when several peripherals share one
    * data line back to the controller, so only the one being addressed drives it. Has no effect
    * in controller mode.
    */
   static auto disable_output() noexcept -> void
   {
      atomic_register_set(hw().cr1, SPI_SSPCR1_SOD_BITS);
   }

   /**
    * @brief Checks whether the module may drive its data output (TX) line in peripheral mode.
    * @return True if the SOD (slave-mode output disable) bit is clear.
    */
   [[nodiscard]] static auto output_enabled() noexcept -> bool
   {
      return not static_cast<bool>(hw().cr1 & SPI_SSPCR1_SOD_BITS);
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
    * @brief Gets the data bits format.
    *
    * Returns 1 after reset, before set_data_bits() is called: DSS resets to a reserved value, so no
    * frame size is configured yet.
    *
    * @return The number of bits per data frame, in the range [4, 16] once configured.
    */
   [[nodiscard]] static auto data_bits() noexcept -> std::uint8_t
   {
      // DSS holds the number of bits minus one.
      const auto dss = (hw().cr0 & SPI_SSPCR0_DSS_BITS) >> SPI_SSPCR0_DSS_LSB;
      return static_cast<std::uint8_t>(dss + 1);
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
    * @brief Gets the clock polarity.
    * @return SpiClockPolarity::idle_high if the SPO bit is set, otherwise idle_low.
    */
   [[nodiscard]] static auto clock_polarity() noexcept -> SpiClockPolarity
   {
      return (hw().cr0 & SPI_SSPCR0_SPO_BITS) ? SpiClockPolarity::idle_high
                                              : SpiClockPolarity::idle_low;
   }

   /**
    * @brief Gets the clock phase.
    * @return SpiClockPhase::second_edge if the SPH bit is set, otherwise first_edge.
    */
   [[nodiscard]] static auto clock_phase() noexcept -> SpiClockPhase
   {
      return (hw().cr0 & SPI_SSPCR0_SPH_BITS) ? SpiClockPhase::second_edge
                                              : SpiClockPhase::first_edge;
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
    * @brief Writes a data frame to the TX FIFO, waiting for room, without reading the RX FIFO.
    *
    * Unlike write(), this leaves received data in the RX FIFO, for an interrupt handler or a
    * later read to collect. It returns once the frame is queued, not once it is sent; see busy().
    *
    * Every frame sent also receives one. If nothing reads the RX FIFO, it fills after 8 frames
    * and later frames are lost, setting the receive_overrun interrupt.
    *
    * @param value The data frame to write.
    */
   template <spi_data_frame T>
   static auto write_only(T value) noexcept -> void
   {
      while (not try_write(value))
      {
      }
   }

   /**
    * @brief Writes data frames to the TX FIFO, waiting for room, without reading the RX FIFO.
    *
    * See write_only(T) for how this differs from write().
    *
    * @param tx_data The data frames to write.
    */
   template <std::ranges::input_range R>
      requires spi_data_range<R>
   static auto write_only(R&& tx_data) noexcept -> void
   {
      for (const auto value : tx_data)
      {
         write_only(value);
      }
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
      {
      }
      while (not try_read(rx_value))
      {
      }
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
    * @brief Simultaneously writes to and reads from the SPI device, N data frames at a time.
    * @tparam N The number of data frames to transfer. Only the first N frames of @p tx_data are
    * sent.
    * @param tx_data The data frames to write.
    * @return An array containing the received data frames.
    */
   template <std::size_t N, std::ranges::input_range R>
   static auto transfer(R&& tx_data) noexcept -> std::array<std::ranges::range_value_t<R>, N>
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
    * @tparam N The number of data frames to read.
    * @param repeated_tx_data A TX data frame to repeatedly write.
    * @return An array of the RX data.
    * @note The type for the data read is deduced from @p repeated_tx_data, so, for example, you
    * must pass std::uint8_t{0xFF} to read 8-bit data frames.
    */
   template <std::size_t N, spi_data_frame T>
   static auto read(T repeated_tx_data) noexcept -> std::array<T, N>
   {
      auto result = std::array<T, N>{};
      transfer(std::views::repeat(repeated_tx_data, N), std::ranges::begin(result));
      return result;
   }

private:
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
};

/// Aliases for the register-level interface of each Spi instance.
using BasicSpi0 = BasicSpi<SpiHardwareAddress_v<0>>;
using BasicSpi1 = BasicSpi<SpiHardwareAddress_v<1>>;

} // namespace ptl
