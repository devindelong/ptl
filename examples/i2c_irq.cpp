/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/gpio/gpio_enums.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/i2c.hpp"
#include "ptl/irq.hpp"
#include "ptl/timer.hpp"

#include <pico/stdlib.h>

#include <cstdint>
#include <cstdio>
#include <tuple>

// Scans the I2C bus with an interrupt handler instead of the blocking transfers. For each address
// it queues a one-byte read and lets the handler collect the result: abort means the transfer
// failed, and stop_detected means it is over either way. Some devices (such as the SHT4x sensors)
// only acknowledge a write, so if the read gets no answer a one-byte write is tried too, as
// i2c_scan does. Output goes to USB stdio, as a table like i2c_scan's.

using I2c = ptl::I2c<PICO_DEFAULT_I2C>;
using I2cIrq = ptl::Irq<I2c::irq>;
using I2cPins = ptl::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;

constexpr auto ADDRESS_COUNT = 1 << 7;
constexpr auto ROW_LENGTH = 16;
constexpr auto PROBE_TIMEOUT_US = 10'000;
constexpr auto SCAN_PERIOD_MS = 1000;

namespace
{
// Written by the handler, read by main().
volatile auto done = false;
volatile auto aborted = false;
volatile auto abort_source = std::uint32_t{0};
volatile auto handler_calls = 0u;

[[nodiscard]] constexpr auto has(ptl::I2cInterrupt sources, ptl::I2cInterrupt source) -> bool
{
   return (sources & source) != ptl::I2cInterrupt::none;
}

void on_i2c()
{
   handler_calls = handler_calls + 1;
   const auto pending = I2c::pending_interrupts();

   // A NACK aborts the transfer. The controller then sends a STOP, so stop_detected follows.
   if (has(pending, ptl::I2cInterrupt::abort))
   {
      aborted = true;
      // Read the reason first: clearing abort also clears it.
      abort_source = I2c::abort_source();
      I2c::clear_interrupts(ptl::I2cInterrupt::abort);
   }

   // Reading the RX FIFO clears receive.
   while (not I2c::receive_buffer_empty())
   {
      std::ignore = I2c::read_raw();
   }

   if (has(pending, ptl::I2cInterrupt::stop_detected))
   {
      I2c::clear_interrupts(ptl::I2cInterrupt::stop_detected);
      done = true;
   }
}

enum class Result
{
   acknowledged, // The device acknowledged its address
   no_device,    // Nothing acknowledged the address
   timed_out,    // The handler never saw the STOP
};

// Queues one command with a STOP after it (the START is sent automatically) and waits for the
// handler to report the outcome.
auto run(bool is_read) -> Result
{
   done = false;
   aborted = false;
   abort_source = 0;
   I2c::write_command({.data = 0, .stop = true, .is_read = is_read});

   const auto start = ptl::Timer0::now();
   while (not done)
   {
      if (ptl::Timer0::now() - start > PROBE_TIMEOUT_US)
      {
         return Result::timed_out;
      }
   }

   // A device that acknowledged its address but rejected the data byte is still there.
   if (aborted and (abort_source & I2C_IC_TX_ABRT_SOURCE_ABRT_7B_ADDR_NOACK_BITS))
   {
      return Result::no_device;
   }
   return Result::acknowledged;
}

// Probes one address and gets the character for the table: '@' if a device answered a read,
// 'w' if it only answered a write, '.' if nothing answered, '?' if a transfer never finished.
auto probe(std::uint8_t address) -> char
{
   if (I2c::is_reserved_address(address))
   {
      return ' ';
   }
   if (not I2c::set_address(address))
   {
      return '?';
   }

   switch (run(true))
   {
   case Result::acknowledged:
      return '@';
   case Result::timed_out:
      return '?';
   case Result::no_device:
      break;
   }

   switch (run(false))
   {
   case Result::acknowledged:
      return 'w';
   case Result::timed_out:
      return '?';
   case Result::no_device:
      break;
   }
   return '.';
}
} // namespace

int main()
{
   stdio_init_all();

   // The bus needs pull-ups. The internal ones are weak, but enough for a short bus at 100 kHz.
   I2cPins::set_function(ptl::GpioFunction::i2c);
   I2cPins::set_pull(ptl::GpioPull::up);

   if (const auto baudrate = I2c::init(ptl::I2cSpeed::standard); not baudrate)
   {
      while (true)
      {
         std::printf("I2C init failed: %s\n", ptl::to_string(baudrate.error().code).data());
         sleep_ms(SCAN_PERIOD_MS);
      }
   }

   I2cIrq::set_handler(on_i2c);
   I2cIrq::enable();
   I2c::enable_interrupts(
      ptl::I2cInterrupt::abort | ptl::I2cInterrupt::stop_detected | ptl::I2cInterrupt::receive);

   while (true)
   {
      handler_calls = 0;
      std::printf("I2C interrupt scan\n");
      std::printf("    0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F\n");
      for (auto address = 0; address < ADDRESS_COUNT; ++address)
      {
         if (address % ROW_LENGTH == 0)
         {
            std::printf("%02X", static_cast<unsigned>(address));
         }
         std::printf("  %c", probe(static_cast<std::uint8_t>(address)));
         if (address % ROW_LENGTH == ROW_LENGTH - 1)
         {
            std::printf("\n");
         }
      }
      std::printf("%u handler call(s)\n\n", handler_calls);
      sleep_ms(SCAN_PERIOD_MS);
   }
}
