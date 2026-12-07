/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/bit.hpp"
#include "ptl/irq.hpp"
#include "ptl/spi.hpp"
#include "ptl/timer.hpp"

#include <pico/stdlib.h>

#include <array>
#include <cstddef>
#include <cstdio>

// Receives SPI data with an interrupt handler. SPI0 runs in loopback mode, so what it sends comes
// straight back and no wiring is needed. The message is longer than the 8-entry RX FIFO, so the
// handler has to empty the FIFO while main() is still sending: the receive interrupt fires when
// the FIFO is half full, and the receive timeout catches the last few bytes. Output goes to USB
// stdio.

using Spi = ptl::Spi0;
using SpiIrq = ptl::Irq<Spi::irq>;

constexpr auto TIME_DELAY_MS = 1000;
constexpr auto RECEIVE_TIMEOUT_US = 10'000;

namespace
{
// Written by the handler, read by main().
std::array<std::byte, 64> received{};
volatile auto received_count = std::size_t{0};
volatile auto handler_calls = 0u;
volatile auto overruns = 0u;

void on_spi()
{
   handler_calls = handler_calls + 1;

   if ((Spi::pending_interrupts() & ptl::SpiInterrupt::receive_overrun) != ptl::SpiInterrupt::none)
   {
      overruns = overruns + 1;
   }

   // Reading the FIFO clears the receive interrupt; the other two are cleared explicitly.
   while (const auto value = Spi::try_read<std::byte>())
   {
      if (const auto index = received_count; index < received.size())
      {
         received[index] = *value;
         received_count = index + 1;
      }
   }
   Spi::clear_interrupts(ptl::SpiInterrupt::receive_timeout | ptl::SpiInterrupt::receive_overrun);
}
} // namespace

int main()
{
   stdio_init_all();

   Spi::init();
   Spi::enable_loopback();
   Spi::enable();

   SpiIrq::set_handler(on_spi);
   SpiIrq::enable();
   Spi::enable_interrupts(
      ptl::SpiInterrupt::receive | ptl::SpiInterrupt::receive_timeout |
      ptl::SpiInterrupt::receive_overrun);

   const auto message = ptl::as_bytes("ptl spi interrupt");

   while (true)
   {
      received_count = 0;
      handler_calls = 0;
      overruns = 0;

      // write_only() only queues the bytes. write() would also read back and discard each received
      // byte, leaving nothing for the handler.
      Spi::write_only(message);

      // Wait for the handler to collect everything, but give up if it stops arriving.
      const auto start = ptl::Timer0::now();
      while (received_count < message.size() and ptl::Timer0::now() - start < RECEIVE_TIMEOUT_US)
      {
      }

      auto matched = std::size_t{0};
      for (auto i = std::size_t{0}; i < message.size() and i < received_count; ++i)
      {
         if (received[i] == message[i])
         {
            ++matched;
         }
      }

      std::printf(
         "SPI interrupt: %zu/%zu bytes matched, %u handler call(s), %u overrun(s)\n", matched,
         message.size(), handler_calls, overruns);
      sleep_ms(TIME_DELAY_MS);
   }
}
