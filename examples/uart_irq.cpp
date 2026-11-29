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
#include "ptl/timer.hpp"
#include "ptl/uart.hpp"

#include <pico/stdlib.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <span>

// Sends and receives through UART0 with one interrupt handler, using internal loopback so no
// wiring is needed. The message is longer than the 32-entry FIFOs, so the handler refills the TX
// FIFO as it drains (transmit) and empties the RX FIFO as it fills (receive, plus
// receive_timeout for the last few bytes). Output goes to USB stdio.

using Uart = ptl::Uart0;
using UartIrq = ptl::Irq<Uart::irq>;

constexpr auto TIME_DELAY_MS = 1000;
constexpr auto TRANSFER_TIMEOUT_US = 100'000;

namespace
{
const auto message = ptl::as_bytes(
   "The quick brown fox jumps over the lazy dog, sent through ptl's UART interrupts.");

// Shared with the handler.
volatile auto sent_count = std::size_t{0};
std::array<std::byte, 128> received{};
volatile auto received_count = std::size_t{0};
volatile auto handler_calls = 0u;
volatile auto errors = 0u;

// Fills the TX FIFO from the message. Once everything is queued, stops the transmit interrupt,
// which would otherwise stay raised with nothing left to send.
void refill_transmit()
{
   auto index = sent_count;
   while (index < message.size() and Uart::try_write(message[index]))
   {
      ++index;
   }
   sent_count = index;

   if (index == message.size())
   {
      Uart::disable_interrupts(ptl::UartInterrupt::transmit);
   }
}

void on_uart()
{
   handler_calls = handler_calls + 1;
   const auto pending = Uart::pending_interrupts();

   if ((pending & ptl::UartInterrupt::transmit) != ptl::UartInterrupt::none)
   {
      refill_transmit();
   }

   // Reading the RX FIFO clears receive and receive_timeout.
   while (not Uart::receive_buffer_empty())
   {
      if (const auto value = Uart::read(); not value)
      {
         errors = errors + 1;
      }
      else if (const auto index = received_count; index < received.size())
      {
         received[index] = *value;
         received_count = index + 1;
      }
   }

   // The error sources are only cleared by writing ICR.
   Uart::clear_interrupts(ptl::UartInterrupt::errors);
}
} // namespace

int main()
{
   stdio_init_all();

   Uart::init({.baudrate_hz = 115'200});
   Uart::enable_loopback();
   Uart::enable();

   // Interrupt earlier than the half-full default in both directions: empty the RX FIFO once it
   // holds 8 bytes, leaving room to spare, and refill the TX FIFO while 24 bytes are still queued,
   // so the line never goes idle between refills. Both mean more interrupts.
   Uart::set_receive_trigger_level(ptl::UartFifoLevel::quarter);
   Uart::set_transmit_trigger_level(ptl::UartFifoLevel::three_quarters);

   UartIrq::set_handler(on_uart);
   UartIrq::enable();
   Uart::enable_interrupts(
      ptl::UartInterrupt::receive | ptl::UartInterrupt::receive_timeout |
      ptl::UartInterrupt::errors);

   while (true)
   {
      sent_count = 0;
      received_count = 0;
      handler_calls = 0;
      errors = 0;

      // The transmit interrupt fires when queued data drains to the trigger level, not when it
      // is enabled with the FIFO empty, so queue the first data before enabling it.
      refill_transmit();
      Uart::enable_interrupts(ptl::UartInterrupt::transmit);

      const auto start = ptl::Timer0::now();
      while (received_count < message.size() and ptl::Timer0::now() - start < TRANSFER_TIMEOUT_US)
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
         "UART interrupt: sent %zu, %zu/%zu bytes matched, %u handler call(s), %u error(s)\n",
         static_cast<std::size_t>(sent_count), matched, message.size(), handler_calls, errors);
      sleep_ms(TIME_DELAY_MS);
   }
}
