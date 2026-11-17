/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

// Probes every 7-bit I2C address and prints a table of the devices that answered:
//
// I2C bus scan at 100000 Hz
//     0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F
// 00                          .  .  .  .  .  .  .  .
// 10  .  .  @  .  .  .  .  .  .  .  .  .  .  .  .  .
// 20  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .
// 30  .  .  .  .  @  .  .  .  .  .  .  .  .  .  .  .
// 40  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .
// 50  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .
// 60  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .  .
// 70  .  .  .  .  .  .  .  .
//
// Here the devices at 0x12 and 0x34 answered.
//
//    @  a device answered a read
//    w  a device answered a write, but not a read
//    .  nothing answered
//    !  the probe failed another way, such as a timeout
//
// The addresses left blank are reserved by the I2C specification and are not probed.

#include "ptl/gpio/gpio.hpp"
#include "ptl/gpio/gpio_function.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/gpio/gpio_pad.hpp"
#include "ptl/i2c/i2c_controller.hpp"
#include "ptl/i2c/i2c_error.hpp"
#include "ptl/i2c/i2c_timing.hpp"

#include <pico/stdlib.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <utility>

namespace
{

using I2c = ptl::I2cController<PICO_DEFAULT_I2C>;
using I2cPins = ptl::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;
using Sda = ptl::Gpio<PICO_DEFAULT_I2C_SDA_PIN>;
using Scl = ptl::Gpio<PICO_DEFAULT_I2C_SCL_PIN>;

// One past the highest 7-bit address.
constexpr auto ADDRESS_COUNT = 1 << 7;

// Addresses per row of the table.
constexpr auto ROW_LENGTH = 16;

// The longest to wait for one address. A probe is two bytes on the bus, which takes about 200
// microseconds at 100 kHz.
constexpr auto PROBE_TIMEOUT = std::chrono::milliseconds{10};

constexpr auto SCAN_PERIOD_MS = 1000;

// The byte sent by the write probe. Zero selects register 0 on most devices and does nothing
// more.
constexpr auto WRITE_PROBE_DATA = std::array{std::byte{0}};

// How many probes ended with each error code during one scan, indexed by the code.
constexpr auto ERROR_CODE_COUNT = std::to_underlying(ptl::I2cErrorCode::aborted) + 1;
auto error_counts = std::array<unsigned, ERROR_CODE_COUNT>{};

// The last probe in a scan that failed for a reason other than nothing answering.
struct Failure
{
   std::uint8_t address;
   ptl::I2cError error;
};
auto last_failure = std::optional<Failure>{};

// Probes an address and gets the character to show for it in the table.
//
// A one-byte read is tried first, because it changes nothing in the device. Some devices only
// acknowledge a read when they have data to send; the SHT4x sensors are one. So if the read gets
// no answer, a one-byte write is tried as well. The device has answered if it acknowledges its
// address, even if it then rejects the data byte.
auto probe(std::uint8_t address) -> char
{
   if (I2c::is_reserved_address(address))
   {
      return ' ';
   }

   const auto read = I2c::probe_for(address, PROBE_TIMEOUT);
   if (read)
   {
      return '@';
   }

   auto error = read.error();
   if (error.code == ptl::I2cErrorCode::address_nack)
   {
      const auto write = I2c::write_for(address, WRITE_PROBE_DATA, PROBE_TIMEOUT);
      if (write or write.error().code == ptl::I2cErrorCode::data_nack)
      {
         return 'w';
      }
      error = write.error();
   }

   ++error_counts[std::to_underlying(error.code)];
   if (error.code == ptl::I2cErrorCode::address_nack)
   {
      return '.';
   }
   last_failure = Failure{.address = address, .error = error};
   return '!';
}

auto scan() -> void
{
   // Clear the screen and move the cursor to the top left.
   std::printf("\033[2J\033[1;1H");

   std::printf("I2C bus scan at %lu Hz\n", static_cast<unsigned long>(I2c::baudrate()));

   // Both lines must read 1 while nothing is happening. A 0 means that line has no working
   // pull-up or something is holding it low, and no probe can start.
   std::printf("Idle levels: SDA=%d SCL=%d\n", Sda::read_input(), Scl::read_input());
   std::printf("    0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F\n");

   error_counts.fill(0);
   last_failure.reset();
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

   // Say why the probes that found nothing failed.
   std::printf("\n");
   for (auto code = 0U; code < error_counts.size(); ++code)
   {
      if (error_counts[code] > 0)
      {
         const auto name = ptl::to_string(static_cast<ptl::I2cErrorCode>(code));
         std::printf("%3u x %s\n", error_counts[code], name.data());
      }
   }

   // The raw abort reason is the IC_TX_ABRT_SOURCE register; see the RP2350 datasheet.
   if (last_failure)
   {
      std::printf(
         "Last failure: address 0x%02X, %s, abort source 0x%08lX\n",
         static_cast<unsigned>(last_failure->address),
         ptl::to_string(last_failure->error.code).data(),
         static_cast<unsigned long>(last_failure->error.abort_source));
   }
}

} // namespace

int main()
{
   stdio_init_all();

   // The bus needs pull-ups. The internal ones are weak, but enough for a short bus at 100 kHz.
   I2cPins::set_function(ptl::GpioFunction::i2c);
   I2cPins::set_pull(ptl::GpioPull::up);

   if (const auto baudrate = I2c::init(ptl::I2cMode::standard); not baudrate)
   {
      while (true)
      {
         std::printf("I2C init failed: %s\n", ptl::to_string(baudrate.error().code).data());
         sleep_ms(SCAN_PERIOD_MS);
      }
   }

   while (true)
   {
      scan();
      sleep_ms(SCAN_PERIOD_MS);
   }
}
