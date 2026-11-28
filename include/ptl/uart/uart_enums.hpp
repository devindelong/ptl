/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <cstdint>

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

} // namespace ptl
