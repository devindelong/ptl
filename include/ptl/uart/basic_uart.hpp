/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/bit.hpp"
#include "ptl/register/address.hpp"
#include "ptl/register/atomic.hpp"
#include "ptl/uart/uart_enums.hpp"

#include <hardware/structs/uart.h>

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <ranges>
#include <utility>

namespace ptl
{

/**
 * @brief A range of std::byte, the UART's data frame type.
 *
 * Frames shorter than 8 bits use the low bits; the rest are ignored when sending and read as 0.
 */
template <typename R>
concept uart_data_range =
   std::ranges::range<R> && std::same_as<std::ranges::range_value_t<R>, std::byte>;

/**
 * @brief Register-level interface to a UART (PL011) block.
 *
 * All members are static. This touches only the UART registers. Anything that needs another
 * block, such as RESETS or the clocks for the baud rate, belongs in a derived class such as Uart.
 * RP2040 and RP2350 use the same UART block.
 *
 * @tparam Address The base address of the UART register block.
 */
template <std::uintptr_t Address>
class BasicUart
{
public:
   /// Depth of each of the TX and RX FIFOs when they are enabled. Without them, the depth is 1.
   static constexpr auto fifo_depth = std::size_t{32};

   /// The fewest and most data bits in a frame.
   static constexpr auto min_data_bits = std::uint8_t{5};
   static constexpr auto max_data_bits = std::uint8_t{8};

   /**
    * @brief A type that holds a value on success or a UartError on failure.
    */
   template <typename T>
   using Expected = std::expected<T, UartError>;

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The UART register struct.
    */
   [[nodiscard]] static auto hw() noexcept -> uart_hw_t&
   {
      return *reinterpret_cast<uart_hw_t*>(Address);
   }

   /**
    * @brief Gets the base address of the UART register block.
    * @return The base address.
    */
   [[nodiscard]] static consteval auto hardware_address() noexcept -> std::uint32_t
   {
      return Address;
   }

   // ------------------------------------------------------------------------------------
   // Enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the UART.
    * @details Sets the UARTEN bit. TX and RX are enabled separately, and both are on at reset.
    */
   static auto enable() noexcept -> void { atomic_register_set(hw().cr, UART_UARTCR_UARTEN_BITS); }

   /**
    * @brief Disables the UART.
    *
    * Clears the UARTEN bit. A frame being sent or received finishes first, but anything left in
    * the TX FIFO is not sent. Call flush() first to send it.
    */
   static auto disable() noexcept -> void
   {
      atomic_register_clear(hw().cr, UART_UARTCR_UARTEN_BITS);
   }

   /**
    * @brief Checks if the UART is enabled.
    * @return True if the UARTEN bit is set.
    */
   [[nodiscard]] static auto enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr & UART_UARTCR_UARTEN_BITS);
   }

   /**
    * @brief Enables the transmitter. On at reset.
    */
   static auto enable_transmit() noexcept -> void
   {
      atomic_register_set(hw().cr, UART_UARTCR_TXE_BITS);
   }

   /**
    * @brief Disables the transmitter. A frame being sent finishes first.
    */
   static auto disable_transmit() noexcept -> void
   {
      atomic_register_clear(hw().cr, UART_UARTCR_TXE_BITS);
   }

   /**
    * @brief Checks if the transmitter is enabled.
    * @return True if the TXE bit is set.
    */
   [[nodiscard]] static auto transmit_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr & UART_UARTCR_TXE_BITS);
   }

   /**
    * @brief Enables the receiver. On at reset.
    */
   static auto enable_receive() noexcept -> void
   {
      atomic_register_set(hw().cr, UART_UARTCR_RXE_BITS);
   }

   /**
    * @brief Disables the receiver. A frame being received finishes first.
    */
   static auto disable_receive() noexcept -> void
   {
      atomic_register_clear(hw().cr, UART_UARTCR_RXE_BITS);
   }

   /**
    * @brief Checks if the receiver is enabled.
    * @return True if the RXE bit is set.
    */
   [[nodiscard]] static auto receive_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr & UART_UARTCR_RXE_BITS);
   }

   /**
    * @brief Enables RX and TX DMA.
    */
   static auto enable_dma() noexcept -> void
   {
      atomic_register_set(hw().dmacr, UART_UARTDMACR_TXDMAE_BITS | UART_UARTDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Disables RX and TX DMA.
    */
   static auto disable_dma() noexcept -> void
   {
      atomic_register_clear(hw().dmacr, UART_UARTDMACR_TXDMAE_BITS | UART_UARTDMACR_RXDMAE_BITS);
   }

   /**
    * @brief Checks whether RX and TX DMA are enabled.
    * @return True if both the TXDMAE and RXDMAE bits are set.
    */
   [[nodiscard]] static auto dma_enabled() noexcept -> bool
   {
      constexpr auto mask = UART_UARTDMACR_TXDMAE_BITS | UART_UARTDMACR_RXDMAE_BITS;
      return (hw().dmacr & mask) == mask;
   }

   /**
    * @brief Enables loopback mode.
    * @details TX is connected to RX inside the block, and the TX pin stays idle.
    */
   static auto enable_loopback() noexcept -> void
   {
      atomic_register_set(hw().cr, UART_UARTCR_LBE_BITS);
   }

   /**
    * @brief Disables loopback mode.
    */
   static auto disable_loopback() noexcept -> void
   {
      atomic_register_clear(hw().cr, UART_UARTCR_LBE_BITS);
   }

   /**
    * @brief Checks whether loopback mode is enabled.
    * @return True if the LBE bit is set.
    */
   [[nodiscard]] static auto loopback_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cr & UART_UARTCR_LBE_BITS);
   }

   /**
    * @brief Sets which hardware flow control lines are used.
    *
    * The CTS and RTS pins must also be set to the UART function. Off at reset.
    *
    * @param flow The flow control lines to use.
    */
   static auto set_flow_control(UartFlowControl flow) noexcept -> void
   {
      write_register_masked(
         hw().cr, flow_control_bits_(flow), UART_UARTCR_CTSEN_BITS | UART_UARTCR_RTSEN_BITS);
   }

   /**
    * @brief Gets which hardware flow control lines are used.
    * @return The flow control set by the CTSEN and RTSEN bits.
    */
   [[nodiscard]] static auto flow_control() noexcept -> UartFlowControl
   {
      const auto cts = static_cast<bool>(hw().cr & UART_UARTCR_CTSEN_BITS);
      const auto rts = static_cast<bool>(hw().cr & UART_UARTCR_RTSEN_BITS);

      if (cts and rts)
      {
         return UartFlowControl::cts_rts;
      }
      if (cts)
      {
         return UartFlowControl::cts;
      }
      return rts ? UartFlowControl::rts : UartFlowControl::none;
   }

   // ------------------------------------------------------------------------------------
   // Line control
   //
   // The PL011 must not have LCR_H changed while it is sending or receiving. Each setter below
   // waits for the TX FIFO to drain, disables the UART while it writes LCR_H, and then restores
   // the enable bit. With CTS flow control on, the wait lasts until the other end lets the
   // FIFO drain.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the frame format.
    * @param data_bits The number of data bits, in the range [5, 8].
    * @param parity The parity bit.
    * @param stop_bits The number of stop bits.
    */
   static auto set_format(std::uint8_t data_bits, UartParity parity, UartStopBits stop_bits) noexcept
      -> void
   {
      assert(data_bits >= min_data_bits && data_bits <= max_data_bits);

      constexpr auto mask = UART_UARTLCR_H_WLEN_BITS | UART_UARTLCR_H_PEN_BITS |
                            UART_UARTLCR_H_EPS_BITS | UART_UARTLCR_H_STP2_BITS;

      // WLEN holds the number of data bits minus five.
      auto value = static_cast<std::uint32_t>(data_bits - min_data_bits) << UART_UARTLCR_H_WLEN_LSB;

      if (parity != UartParity::none)
      {
         value |= UART_UARTLCR_H_PEN_BITS;
      }
      if (parity == UartParity::even)
      {
         value |= UART_UARTLCR_H_EPS_BITS;
      }
      if (stop_bits == UartStopBits::two)
      {
         value |= UART_UARTLCR_H_STP2_BITS;
      }

      write_line_control_(value, mask);
   }

   /**
    * @brief Gets the number of data bits per frame.
    * @return The number of data bits, in the range [5, 8]. 5 at reset.
    */
   [[nodiscard]] static auto data_bits() noexcept -> std::uint8_t
   {
      const auto wlen = (hw().lcr_h & UART_UARTLCR_H_WLEN_BITS) >> UART_UARTLCR_H_WLEN_LSB;
      return static_cast<std::uint8_t>(wlen + min_data_bits);
   }

   /**
    * @brief Gets the parity bit setting.
    * @return The parity. UartParity::none at reset.
    */
   [[nodiscard]] static auto parity() noexcept -> UartParity
   {
      if (not(hw().lcr_h & UART_UARTLCR_H_PEN_BITS))
      {
         return UartParity::none;
      }
      return (hw().lcr_h & UART_UARTLCR_H_EPS_BITS) ? UartParity::even : UartParity::odd;
   }

   /**
    * @brief Gets the number of stop bits.
    * @return The number of stop bits. UartStopBits::one at reset.
    */
   [[nodiscard]] static auto stop_bits() noexcept -> UartStopBits
   {
      return (hw().lcr_h & UART_UARTLCR_H_STP2_BITS) ? UartStopBits::two : UartStopBits::one;
   }

   /**
    * @brief Enables the 32-entry TX and RX FIFOs. Off at reset, which leaves a 1-entry buffer.
    */
   static auto enable_fifos() noexcept -> void
   {
      write_line_control_(UART_UARTLCR_H_FEN_BITS, UART_UARTLCR_H_FEN_BITS);
   }

   /**
    * @brief Disables the FIFOs, leaving a 1-entry buffer in each direction.
    */
   static auto disable_fifos() noexcept -> void
   {
      write_line_control_(0, UART_UARTLCR_H_FEN_BITS);
   }

   /**
    * @brief Checks whether the FIFOs are enabled.
    * @return True if the FEN bit is set.
    */
   [[nodiscard]] static auto fifos_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().lcr_h & UART_UARTLCR_H_FEN_BITS);
   }

   /**
    * @brief Starts sending a break: holds TX low until stop_break() is called.
    *
    * Unlike the other line control setters, this does not wait for the TX FIFO or disable the
    * UART. The break starts once the current frame has been sent.
    */
   static auto start_break() noexcept -> void
   {
      atomic_register_set(hw().lcr_h, UART_UARTLCR_H_BRK_BITS);
   }

   /**
    * @brief Stops sending a break. Hold the break for at least two whole frames first.
    */
   static auto stop_break() noexcept -> void
   {
      atomic_register_clear(hw().lcr_h, UART_UARTLCR_H_BRK_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Interrupts
   //
   // All the sources are ORed into the UART's interrupt line, Uart::irq. Install a handler on
   // that line with ptl::Irq, then enable the sources here.
   //
   // receive is raised when the RX FIFO reaches its trigger level (half full at reset; with the
   // FIFOs off, any byte) and clears once the handler reads below it. receive_timeout catches
   // the bytes left under the trigger level once the line goes quiet.
   //
   // transmit is raised by a transition, not a level: it is set when queued data drains to the
   // TX FIFO's trigger level (half full at reset), not when the interrupt is enabled with the
   // FIFO already empty. So write the first data, then enable it; refill the FIFO in the handler,
   // and disable it once the last data is queued.
   //
   // A lower RX level and a higher TX level react sooner, at the cost of more interrupts.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets how full the RX FIFO gets before the receive interrupt triggers.
    * @param level The fill level that triggers it. UartFifoLevel::half at reset.
    */
   static auto set_receive_trigger_level(UartFifoLevel level) noexcept -> void
   {
      write_register_masked(
         hw().ifls, std::uint32_t{std::to_underlying(level)} << UART_UARTIFLS_RXIFLSEL_LSB,
         UART_UARTIFLS_RXIFLSEL_BITS);
   }

   /**
    * @brief Gets how full the RX FIFO gets before the receive interrupt triggers.
    * @return The trigger level.
    */
   [[nodiscard]] static auto receive_trigger_level() noexcept -> UartFifoLevel
   {
      return static_cast<UartFifoLevel>(
         (hw().ifls & UART_UARTIFLS_RXIFLSEL_BITS) >> UART_UARTIFLS_RXIFLSEL_LSB);
   }

   /**
    * @brief Sets how far the TX FIFO drains before the transmit interrupt triggers.
    * @param level The fill level that triggers it. UartFifoLevel::half at reset.
    */
   static auto set_transmit_trigger_level(UartFifoLevel level) noexcept -> void
   {
      write_register_masked(
         hw().ifls, std::uint32_t{std::to_underlying(level)} << UART_UARTIFLS_TXIFLSEL_LSB,
         UART_UARTIFLS_TXIFLSEL_BITS);
   }

   /**
    * @brief Gets how far the TX FIFO drains before the transmit interrupt triggers.
    * @return The trigger level.
    */
   [[nodiscard]] static auto transmit_trigger_level() noexcept -> UartFifoLevel
   {
      return static_cast<UartFifoLevel>(
         (hw().ifls & UART_UARTIFLS_TXIFLSEL_BITS) >> UART_UARTIFLS_TXIFLSEL_LSB);
   }

   /**
    * @brief Lets interrupt sources raise the UART's interrupt line. Off at reset.
    * @param sources The sources to enable. Others keep their state.
    */
   static auto enable_interrupts(UartInterrupt sources) noexcept -> void
   {
      atomic_register_set(hw().imsc, std::to_underlying(sources));
   }

   /**
    * @brief Stops interrupt sources from raising the UART's interrupt line.
    * @param sources The sources to disable. Others keep their state.
    */
   static auto disable_interrupts(UartInterrupt sources) noexcept -> void
   {
      atomic_register_clear(hw().imsc, std::to_underlying(sources));
   }

   /**
    * @brief Gets the enabled interrupt sources.
    * @return The sources set in IMSC.
    */
   [[nodiscard]] static auto enabled_interrupts() noexcept -> UartInterrupt
   {
      return static_cast<UartInterrupt>(hw().imsc & std::to_underlying(UartInterrupt::all));
   }

   /**
    * @brief Gets the enabled sources that are raised now, which are what is raising the line.
    * @return The sources set in MIS.
    */
   [[nodiscard]] static auto pending_interrupts() noexcept -> UartInterrupt
   {
      return static_cast<UartInterrupt>(hw().mis & std::to_underlying(UartInterrupt::all));
   }

   /**
    * @brief Clears interrupt sources.
    *
    * Every source can be cleared this way. The error sources and clear_to_send must be: nothing
    * else clears them. receive, transmit and receive_timeout also clear themselves once the FIFO
    * is read or filled.
    *
    * @param sources The sources to clear.
    */
   static auto clear_interrupts(UartInterrupt sources) noexcept -> void
   {
      hw().icr = std::to_underlying(sources & UartInterrupt::all);
   }

   // ------------------------------------------------------------------------------------
   // Status
   // ------------------------------------------------------------------------------------

   /**
    * @brief Checks if the UART is busy sending.
    *
    * Busy while the TX FIFO is not empty or a frame is being sent, whether or not the UART is
    * enabled.
    *
    * @return True if busy.
    */
   [[nodiscard]] static auto busy() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_BUSY_BITS);
   }

   /**
    * @brief Checks if the TX FIFO (or the 1-entry buffer, without FIFOs) is full.
    * @return True if full.
    */
   [[nodiscard]] static auto transmit_buffer_full() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_TXFF_BITS);
   }

   /**
    * @brief Checks if the TX FIFO (or the 1-entry buffer, without FIFOs) is empty.
    *
    * Empty does not mean the last frame has been sent; use busy() for that.
    *
    * @return True if empty.
    */
   [[nodiscard]] static auto transmit_buffer_empty() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_TXFE_BITS);
   }

   /**
    * @brief Checks if the RX FIFO (or the 1-entry buffer, without FIFOs) is full.
    * @return True if full.
    */
   [[nodiscard]] static auto receive_buffer_full() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_RXFF_BITS);
   }

   /**
    * @brief Checks if the RX FIFO (or the 1-entry buffer, without FIFOs) is empty.
    * @return True if empty.
    */
   [[nodiscard]] static auto receive_buffer_empty() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_RXFE_BITS);
   }

   /**
    * @brief Checks if the other end is asserting CTS (clear to send).
    * @return True if the CTS input is asserted (low on the pin).
    */
   [[nodiscard]] static auto clear_to_send() noexcept -> bool
   {
      return static_cast<bool>(hw().fr & UART_UARTFR_CTS_BITS);
   }

   /**
    * @brief Waits until everything in the TX FIFO has been sent.
    */
   static auto flush() noexcept -> void
   {
      while (busy())
      {
      }
   }

   // ------------------------------------------------------------------------------------
   // Transfers
   // ------------------------------------------------------------------------------------

   /**
    * @brief Writes to the data register without any FIFO checks.
    * @param value The data frame to write.
    */
   static auto write_raw(std::byte value) noexcept -> void
   {
      hw().dr = std::to_integer<std::uint32_t>(value);
   }

   /**
    * @brief Reads the data register without any FIFO checks.
    *
    * Bits 0-7 hold the data and bits 8-11 the framing, parity, break and overrun errors for it.
    *
    * @return The raw data register value.
    */
   [[nodiscard]] static auto read_raw() noexcept -> std::uint32_t { return hw().dr; }

   /**
    * @brief Writes a data frame to the TX FIFO if it has room.
    * @param value The data frame to write.
    * @return True if the frame was written, false if the TX FIFO was full.
    */
   static auto try_write(std::byte value) noexcept -> bool
   {
      if (not transmit_buffer_full())
      {
         write_raw(value);
         return true;
      }
      return false;
   }

   /**
    * @brief Writes a data frame, waiting for room in the TX FIFO.
    *
    * Returns once the frame is in the FIFO, not once it is sent; see flush().
    *
    * @param value The data frame to write.
    */
   static auto write(std::byte value) noexcept -> void
   {
      while (not try_write(value))
      {
      }
   }

   /**
    * @brief Writes data frames, waiting for room in the TX FIFO as needed.
    *
    * Returns once the last frame is in the FIFO, not once it is sent; see flush().
    *
    * @param data The data frames to write.
    */
   template <std::ranges::input_range R>
      requires uart_data_range<R>
   static auto write(R&& data) noexcept -> void
   {
      for (auto value : data)
      {
         write(value);
      }
   }

   /**
    * @brief Reads a data frame from the RX FIFO if one is there.
    *
    * Reading the frame removes it from the FIFO, along with its errors. A frame with errors still
    * carries data, but it is usually not worth using.
    *
    * @return The data frame, a UartError with only @c empty set if there was none, or the errors
    * recorded with the frame.
    */
   [[nodiscard]] static auto try_read() noexcept -> Expected<std::byte>
   {
      if (receive_buffer_empty())
      {
         return std::unexpected{UartError{.empty = true}};
      }
      return from_register_(read_raw());
   }

   /**
    * @brief Reads a data frame, waiting until one arrives.
    *
    * Waits forever if nothing arrives; use try_read() to poll instead.
    *
    * @return The data frame, or the errors recorded with it.
    */
   [[nodiscard]] static auto read() noexcept -> Expected<std::byte>
   {
      while (receive_buffer_empty())
      {
      }
      return from_register_(read_raw());
   }

   /**
    * @brief Reads N data frames, waiting until they all arrive.
    *
    * Waits forever if they do not; see Uart::try_read_until() for a version that gives up. If a
    * frame carries errors, this stops there and the frames already read are lost.
    *
    * @tparam N The number of frames to read.
    * @return The frames, or the errors recorded with the first bad frame.
    */
   template <std::size_t N>
   [[nodiscard]] static auto read() noexcept -> Expected<ByteArray<N>>
   {
      return read_array_<N>([] { return BasicUart::read(); });
   }

   /**
    * @brief Discards everything in the RX FIFO.
    */
   static auto clear_receive_buffer() noexcept -> void
   {
      while (not receive_buffer_empty())
      {
         std::ignore = read_raw();
      }
   }

protected:
   template <std::size_t N, typename ReadFunc>
   [[nodiscard]] static auto read_array_(ReadFunc read_func) noexcept -> Expected<ByteArray<N>>
   {
      auto result = ByteArray<N>{};
      for (auto& byte : result)
      {
         auto frame = std::invoke(read_func);
         if (not frame)
         {
            return std::unexpected{frame.error()};
         }
         byte = *frame;
      }
      return result;
   }

   /**
    * @brief Writes LCR_H safely, as described in the Line control section.
    *
    * Any write to LCR_H, even with an empty mask, also latches new IBRD and FBRD values.
    *
    * @param value The new bits.
    * @param mask The bits to change.
    */
   static auto write_line_control_(std::uint32_t value, std::uint32_t mask) noexcept -> void
   {
      const auto was_enabled = enabled();
      if (was_enabled)
      {
         flush();
         disable();
      }

      write_register_masked(hw().lcr_h, value, mask);

      if (was_enabled)
      {
         enable();
      }
   }

private:
   [[nodiscard]] static constexpr auto flow_control_bits_(UartFlowControl flow) noexcept
      -> std::uint32_t
   {
      switch (flow)
      {
      case UartFlowControl::none:
         return 0;
      case UartFlowControl::cts:
         return UART_UARTCR_CTSEN_BITS;
      case UartFlowControl::rts:
         return UART_UARTCR_RTSEN_BITS;
      case UartFlowControl::cts_rts:
         return UART_UARTCR_CTSEN_BITS | UART_UARTCR_RTSEN_BITS;
      }

      std::unreachable();
   }

   /**
    * @brief Splits a data register value into the data frame or its errors.
    */
   [[nodiscard]] static constexpr auto from_register_(std::uint32_t reg) noexcept
      -> Expected<std::byte>
   {
      const auto error = UartError{
         .overrun = static_cast<bool>(reg & UART_UARTDR_OE_BITS),
         .break_condition = static_cast<bool>(reg & UART_UARTDR_BE_BITS),
         .parity = static_cast<bool>(reg & UART_UARTDR_PE_BITS),
         .framing = static_cast<bool>(reg & UART_UARTDR_FE_BITS),
      };

      if (error.any())
      {
         return std::unexpected{error};
      }
      return static_cast<std::byte>(reg & UART_UARTDR_DATA_BITS);
   }
};

/// Aliases for the register-level interface of each Uart instance.
using BasicUart0 = BasicUart<UartHardwareAddress_v<0>>;
using BasicUart1 = BasicUart<UartHardwareAddress_v<1>>;

} // namespace ptl
