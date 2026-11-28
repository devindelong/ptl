/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/bit.hpp"
#include "ptl/uart.hpp"

#include <pico/stdlib.h>

#include <cstddef>
#include <cstdio>

// Sends bytes through UART0 with internal loopback on, so no wiring is needed, and checks that
// the same bytes come back. Output goes to USB stdio. To test the real pins instead, set the TX
// and RX pins to GpioFunction::uart, wire TX to RX, and remove enable_loopback().

constexpr auto TIME_DELAY_MS = 1000;

using Uart = ptl::Uart<0>;

int main()
{
   stdio_init_all();

   const auto baudrate = Uart::init({.baudrate_hz = 115'200});
   Uart::enable_loopback();
   Uart::enable();

   std::printf("UART0 baud rate: %lu\n", static_cast<unsigned long>(baudrate));

   const auto message = ptl::as_bytes("ptl uart");

   while (true)
   {
      Uart::write(message);

      auto matched = std::size_t{0};
      for (auto expected : message)
      {
         if (auto byte = Uart::read(); not byte)
         {
            const auto error = byte.error();
            std::printf(
               "RX error: overrun=%i break=%i parity=%i framing=%i\n", error.overrun,
               error.break_condition, error.parity, error.framing);
         }
         else if (*byte == expected)
         {
            ++matched;
         }
         else
         {
            std::printf(
               "Expected 0x%02X, got 0x%02X\n", std::to_integer<unsigned>(expected),
               std::to_integer<unsigned>(*byte));
         }
      }

      std::printf("Loopback: %zu/%zu bytes matched\n", matched, message.size());
      sleep_ms(TIME_DELAY_MS);
   }
}
