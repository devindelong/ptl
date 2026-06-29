/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/i2c/devices/max17048.hpp"
#include "picocpp/i2c/controller.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

namespace picocpp::i2c
{
namespace
{
// The 7-bit i2c address of the device.
constexpr auto i2c_address = std::uint8_t{0x36};

// ── Table 2. Register Summary ────────────────────────────────────────────────
//
// | Addr    | Name      | LSB           | R/W | Default | Description                          |
// |---------|-----------|---------------|-----|---------|--------------------------------------|
// | 0x02    | VCELL     | 78.125uV/cell | R   | —       | ADC measurement of VCELL             |
// | 0x04    | SOC       | 1%/256        | R   | —       | Battery state of charge              |
// | 0x06    | MODE      | —             | W   | 0x0000  | Quick-start, hibernate, sleep mode   |
// | 0x08    | VERSION   | —             | R   | 0x001_  | IC production version                |
// | 0x0A    | HIBRT     | —             | R/W | 0x8030  | Hibernate mode entry/exit thresholds |
// | 0x0C    | CONFIG    | —             | R/W | 0x971C  | Sleep, alert indicators, compensation|
// | 0x14    | VALRT     | —             | R/W | 0x00FF  | VCELL alert range thresholds         |
// | 0x16    | CRATE     | 0.208%/hr     | R   | —       | Approx. charge/discharge rate        |
// | 0x18    | VRESET/ID | —             | R/W | 0x96__  | VCELL reset threshold; chip ID       |
// | 0x1A    | STATUS    | —             | R/W | 0x01__  | Alert status: VH, VL, VR, HD, SC, RI |
// | 0x40–7F | TABLE     | —             | W   | —       | Battery model parameters             |
// | 0xFE    | CMD       | —             | R/W | 0xFFFF  | Sends POR command                    |

// ADC measurement of VCELL
constexpr auto vcell_register = std::byte{0x02};
// Battery state of charge
constexpr auto soc_register = std::byte{0x04};
// Initiates quick-start, reports hibernate mode, and enables sleep mode.
constexpr auto mode_register = std::byte{0x06};
// IC production version.  */
constexpr auto version_register = std::byte{0x08};
// Controls thresholds for entering and exiting hibernate mode.
constexpr auto hibernate_register = std::byte{0x0A};
// Compensation to optimize performance, sleep mode, alert indicators, and configuration.
constexpr auto config_register = std::byte{0x0C};
// Configures the VCELL range outside of which alerts are generated.
constexpr auto voltage_alert_register = std::byte{0x14};
// Approximate charge or discharge rate of the battery.
constexpr auto charge_rate_register = std::byte{0x16};
// Configures VCELL threshold below which the IC resets itself, ID is a one-time
// factory-programmable identifier.
constexpr auto voltage_reset_register = std::byte{0x18};
// Indicates overvoltage, undervoltage, SOC change, SOC low, and reset alerts.
constexpr auto status_register = std::byte{0x1A};
// Sends POR command.
constexpr auto command_register = std::byte{0xFE};

// --------------------------------------------------------------------------
// Register bits
// --------------------------------------------------------------------------

// W - Enables sleep mode (the SLEEP bit in the CONFIG register engages sleep)
constexpr auto mode_enable_sleep = std::uint16_t{0x2000};
// R - Indicates when the IC is in hibernate mode
constexpr auto mode_hibernate_status = std::uint16_t{0x1000};
// W - This also clears the EnSleep bit
constexpr auto mode_quick_start = std::uint16_t{0x4000};

// R/W - Causes the device to completely reset as if power were removed.
constexpr auto command_por = std::uint16_t{0x5400};

// Always use hibernate mode.
constexpr auto hibernate_enable = std::uint16_t{0xFFFF};
// Disable hibernate mode.
constexpr auto hibernate_disable = std::uint16_t{0x0000};

} // namespace

// --------------------------------------------------------------------------
// Public Members (max17048::alert_flags)
// --------------------------------------------------------------------------

auto max17048::alert_flags::from_int(register_value_type raw) noexcept -> alert_flags
{
   return {
      .reset_indicator = static_cast<bool>(raw & bit_value(8)),
      .voltage_high = static_cast<bool>(raw & bit_value(9)),
      .voltage_low = static_cast<bool>(raw & bit_value(10)),
      .voltage_reset = static_cast<bool>(raw & bit_value(11)),
      .soc_low = static_cast<bool>(raw & bit_value(12)),
      .soc_change = static_cast<bool>(raw & bit_value(13))};
}

// --------------------------------------------------------------------------
// Public Members (max17048)
// --------------------------------------------------------------------------

auto max17048::read_version() noexcept -> expected_type<register_value_type>
{
   return read_register(version_register);
}

auto max17048::read_voltage() noexcept -> expected_type<std::uint32_t>
{
   // Cell voltage in millivolts (e.g. 3700 = 3.700 V).
   // Resolution: 1.25 mV (= 16 × 78.125 µV per datasheet LSB).
   // 1 LSB = 78.125µV, full 16-bit value
   // voltage_mV = raw * 78125 / 1000000
   //            = raw * 5 / 64
   return read_register(vcell_register)
      .transform([](register_value_type raw)
                 { return (static_cast<std::uint32_t>(raw) * 5u) / 64u; });
}

auto max17048::read_raw_charge() noexcept -> expected_type<std::tuple<std::uint8_t, std::uint8_t>>
{
   // State of charge as a raw 16-bit value.
   //   Bits [15:8] — integer percent (0–100)
   //   Bits  [7:0] — fractional 1/256 percent
   return read_register(soc_register)
      .transform(
         [](register_value_type raw)
         {
            return std::make_tuple(
               static_cast<std::uint8_t>((raw & 0xFF00) >> 8),
               static_cast<std::uint8_t>(raw & 0x00FF));
         });
}

auto max17048::read_charge() noexcept -> expected_type<std::uint8_t>
{
   return read_raw_charge().transform([](auto charge) { return std::get<0>(charge); });
}

auto max17048::read_precise_charge() noexcept -> expected_type<float>
{
   return read_raw_charge().transform(
      [](auto charge)
      {
         return static_cast<float>(std::get<0>(charge)) +
                static_cast<float>(std::get<1>(charge)) / 256.0f;
      });
}

[[nodiscard]] auto max17048::read_alerts() noexcept -> expected_type<alert_flags>
{
   return read_register(status_register)
      .transform([](register_value_type raw) { return alert_flags::from_int(raw); });
}

auto max17048::clear_alerts() noexcept -> expected_type<void>
{
   // Not going to work properly.
   return write_register(status_register, 0x0000);
}

auto max17048::quick_start() noexcept -> expected_type<void>
{
   return write_register(mode_register, mode_quick_start);
}

auto max17048::reset() noexcept -> expected_type<void>
{
   return write_register(command_register, command_por);
}

// --------------------------------------------------------------------------
// Private Members (max17048)
// --------------------------------------------------------------------------

constexpr auto max17048::to_uint16(std::span<const std::byte> buffer) noexcept
   -> register_value_type
{
   return (std::to_integer<register_value_type>(buffer[0]) << 8) |
          std::to_integer<register_value_type>(buffer[1]);
}

constexpr auto max17048::convert_sdk_error(pico_error_codes sdk_error) noexcept -> i2c_error
{
   switch (sdk_error)
   {
   case PICO_ERROR_GENERIC:
      return i2c_error::device_not_found;
   case PICO_ERROR_TIMEOUT:
      return i2c_error::timed_out;
   default:
      return i2c_error::unknown;
   }
}

auto max17048::i2c_write(std::span<const std::byte> data, bool nostop) noexcept
   -> expected_type<void>
{
   auto transform_value = [&](std::size_t bytes_transferred) -> expected_type<void>
   {
      if (bytes_transferred < data.size())
         return std::unexpected{i2c_error::incomplete_transfer};
      return expected_type<void>{};
   };

   return i2c_controller_.write_blocking(i2c_address, data, nostop)
      .transform_error(&max17048::convert_sdk_error)
      .and_then(transform_value);
}

auto max17048::i2c_read() noexcept -> expected_type<register_value_type>
{
   auto buffer = receive_buffer_type{};
   auto transform_value = [&](std::size_t bytes_transferred) -> expected_type<register_value_type>
   {
      if (bytes_transferred < buffer.size())
         return std::unexpected{i2c_error::incomplete_transfer};
      return to_uint16(buffer);
   };

   return i2c_controller_.read_blocking(i2c_address, buffer)
      .transform_error(&max17048::convert_sdk_error)
      .and_then(transform_value);
}

auto max17048::read_register(std::byte reg) noexcept -> expected_type<register_value_type>
{
   auto rx_buffer = receive_buffer_type{};
   return i2c_write({std::addressof(reg), 1}, true).and_then([this]() { return i2c_read(); });
}

auto max17048::write_register(std::byte reg, register_value_type value) noexcept
   -> expected_type<void>
{
   const auto tx_buffer = transmit_buffer_type{
      reg,                                // register
      static_cast<std::byte>(value >> 8), // high byte
      static_cast<std::byte>(value),      // low byte
   };

   return i2c_write(tx_buffer);
}

} // namespace picocpp::i2c
