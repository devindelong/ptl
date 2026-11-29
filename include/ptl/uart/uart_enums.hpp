/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/platform_defs.h>
#include <hardware/regs/uart.h>

#include <cstdint>
#include <utility>

namespace ptl
{

/**
 * @brief The parity bit sent after the data bits of each frame.
 */
enum class UartParity : std::uint8_t
{
   none, ///< No parity bit
   even, ///< The parity bit makes the number of 1s even
   odd,  ///< The parity bit makes the number of 1s odd
};

/**
 * @brief The number of stop bits sent at the end of each frame.
 */
enum class UartStopBits : std::uint8_t
{
   one = 1,
   two = 2,
};

/**
 * @brief Which hardware flow control lines the UART uses.
 */
enum class UartFlowControl : std::uint8_t
{
   none,    ///< Ignore CTS and leave RTS alone
   cts,     ///< Only transmit while CTS is asserted
   rts,     ///< Assert RTS while the RX FIFO has room
   cts_rts, ///< Both
};

/**
 * @brief What went wrong while receiving a byte.
 *
 * The UART records overrun, break, parity and framing errors per byte, and more than one can be
 * set for the same byte. @c empty is set on its own, when there was no byte to read.
 */
struct UartError
{
   bool empty{false};           ///< The RX FIFO had no byte to read; try again later
   bool overrun{false};         ///< The RX FIFO was full, so at least one later byte was lost
   bool break_condition{false}; ///< RX was held low for longer than a whole frame
   bool parity{false};          ///< The parity bit did not match the data bits
   bool framing{false};         ///< The stop bit was missing

   /**
    * @brief Checks whether any flag is set, including @c empty.
    * @return True if any of the flags is set.
    */
   [[nodiscard]] constexpr auto any() const noexcept -> bool
   {
      return empty or overrun or break_condition or parity or framing;
   }

   [[nodiscard]] constexpr auto operator==(UartError const&) const noexcept -> bool = default;
};

/**
 * @brief How full a FIFO is when its interrupt triggers, as a fraction of the 32 entries.
 *
 * The RX interrupt triggers when the RX FIFO fills to the level or above; the TX interrupt when
 * the TX FIFO drains to the level or below. The values are the UARTIFLS field encodings.
 */
enum class UartFifoLevel : std::uint8_t
{
   eighth = 0,         ///< 4 entries
   quarter = 1,        ///< 8 entries
   half = 2,           ///< 16 entries (the reset level)
   three_quarters = 3, ///< 24 entries
   seven_eighths = 4,  ///< 28 entries
};

/**
 * @brief The UART's interrupt sources. Combine them with |.
 *
 * All of them are ORed into the UART's one interrupt line (Uart::irq). The modem status
 * interrupts for DSR, DCD and RI are left out: those signals are not connected on RP2040 or
 * RP2350.
 */
enum class UartInterrupt : std::uint16_t
{
   none = 0,                                  ///< No sources
   clear_to_send = UART_UARTIMSC_CTSMIM_BITS, ///< The CTS input changed
   receive = UART_UARTIMSC_RXIM_BITS,         ///< The RX FIFO reached its trigger level
   transmit = UART_UARTIMSC_TXIM_BITS,        ///< The TX FIFO drained to its trigger level
   receive_timeout = UART_UARTIMSC_RTIM_BITS, ///< RX FIFO not empty and idle for 32 bit periods
   framing = UART_UARTIMSC_FEIM_BITS,         ///< A received frame had no stop bit
   parity = UART_UARTIMSC_PEIM_BITS,          ///< A received frame had the wrong parity bit
   break_condition = UART_UARTIMSC_BEIM_BITS, ///< RX was held low for longer than a frame
   overrun = UART_UARTIMSC_OEIM_BITS,         ///< Data arrived while the RX FIFO was full
   errors = framing | parity | break_condition | overrun,               ///< Every receive error
   all = clear_to_send | receive | transmit | receive_timeout | errors, ///< Every source
};

[[nodiscard]] constexpr auto operator|(UartInterrupt lhs, UartInterrupt rhs) noexcept
   -> UartInterrupt
{
   return static_cast<UartInterrupt>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator&(UartInterrupt lhs, UartInterrupt rhs) noexcept
   -> UartInterrupt
{
   return static_cast<UartInterrupt>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

} // namespace ptl
