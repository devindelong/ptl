/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/i2c/devices/max17048.hpp"
#include "picocpp/bit.hpp"
#include "picocpp/endian.hpp"
#include "picocpp/i2c/controller.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace picocpp::i2c
{
namespace
{

// ---------------------------------------------------------------------------------------------|
// Table 2. Register Summary                                                                    |
// ---------------------------------------------------------------------------------------------|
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
// ---------------------------------------------------------------------------------------------|

// VCELL - ADC measurement of vell voltage.
constexpr auto vcell_register = std::byte{0x02};
// SOC - Battery state of charge.
constexpr auto soc_register = std::byte{0x04};
// MODE - Initiates quick-start, reports hibernate mode, and enables sleep mode.
constexpr auto mode_register = std::byte{0x06};
// VERSION - IC production version.
constexpr auto version_register = std::byte{0x08};
// HIBRT - Controls thresholds for entering and exiting hibernate mode.
constexpr auto hibernate_register = std::byte{0x0A};
// CONFIG - Compensation to optimize performance, sleep mode, alert indicators, and configuration.
constexpr auto config_register = std::byte{0x0C};
// VALRT - Configures the VCELL range outside of which alerts are generated.
constexpr auto voltage_alert_register = std::byte{0x14};
// CRATE - Approximate charge or discharge rate of the battery.
constexpr auto charge_rate_register = std::byte{0x16};
// VRESER/ID - Configures VCELL threshold below which the IC resets itself, ID is a one-time
// factory-programmable identifier.
constexpr auto vreset_id_register = std::byte{0x18};
// STATUS - Indicates overvoltage, undervoltage, SOC change, SOC low, and reset alerts.
constexpr auto status_register = std::byte{0x1A};
// CMD - Sends POR command.
constexpr auto command_register = std::byte{0xFE};

// --------------------------------------------------------------------------
// MODE - Register bits
// --------------------------------------------------------------------------

// W - Enables sleep mode (the SLEEP bit in the CONFIG register engages sleep).
constexpr auto mode_enable_sleep = std::uint16_t{0x2000};
// R - Indicates when the IC is in hibernate mode.
constexpr auto mode_hibernate_status = std::uint16_t{0x1000};
// W - This also clears the EnSleep bit.
constexpr auto mode_quick_start = std::uint16_t{0x4000};

// --------------------------------------------------------------------------
// POR - Register bits
// --------------------------------------------------------------------------

// R/W - Causes the device to completely reset as if power were removed.
constexpr auto command_por = std::uint16_t{0x5400};

// --------------------------------------------------------------------------
// HIBRT - Register bits
// --------------------------------------------------------------------------

// Always use hibernate mode.
constexpr auto hibernate_enable = std::uint16_t{0xFFFF};
// Disable hibernate mode.
constexpr auto hibernate_disable = std::uint16_t{0x0000};

} // namespace

// --------------------------------------------------------------------------
// Public Members (Max17048::AlertFlags)
// --------------------------------------------------------------------------

auto Max17048::AlertFlags::from_int(RegisterValue raw) noexcept -> AlertFlags
{
   return {
      .reset_indicator = static_cast<bool>(bits_at(raw, 8)),
      .voltage_high = static_cast<bool>(bits_at(raw, 9)),
      .voltage_low = static_cast<bool>(bits_at(raw, 10)),
      .voltage_reset = static_cast<bool>(bits_at(raw, 11)),
      .soc_low = static_cast<bool>(bits_at(raw, 12)),
      .soc_change = static_cast<bool>(bits_at(raw, 13))};
}
// --------------------------------------------------------------------------
// Public Members (Max17048::VoltageResetID)
// --------------------------------------------------------------------------

auto Max17048::VoltageResetID::clamp_voltage(std::uint16_t input_voltage_mv) noexcept
   -> std::uint16_t
{
   return std::clamp(input_voltage_mv, min_voltage_mv, max_voltage_mv);
}

auto Max17048::VoltageResetID::from_int(RegisterValue raw) noexcept -> VoltageResetID
{
   auto bytes = to_bytes(raw);
   // Unique identifier of the IC is the lowest byte.
   auto real_id = static_cast<std::uint8_t>(bytes[0]);
   // Convert upper 7 bits of the upper byte to a real voltage value.
   auto vreset = std::to_underlying(bytes[1]);
   auto real_voltage = static_cast<std::uint16_t>(mv_units * shr(vreset, 1));
   // Get the analog comparator disabled value from the lowest bit of the upper byte.
   auto analog_comp = static_cast<bool>(bits_at(vreset, 0));

   // Return the VoltageResetID struct.
   return {.voltage_level = real_voltage, .id = real_id, .disable_analog_comparator = analog_comp};
}

auto Max17048::VoltageResetID::to_int(VoltageResetID const& vreset) noexcept -> RegisterValue
{
   // Convert the voltage level back to it's raw integral form for the IC.
   auto raw_voltage = clamp_voltage(vreset.voltage_level) / mv_units;
   // Convert to a byte and set the upper 7 bits to the raw integral voltage value. The lowest
   // bit is the analog comparator disable bit. Also set that bit if the bool value for that is
   // true.
   auto voltage_byte =
      static_cast<std::byte>(set_bits_if(shl(raw_voltage, 1), vreset.disable_analog_comparator, 0));
   // The lowest byte is a unique identifer for the IC.
   auto id_byte = static_cast<std::byte>(vreset.id);
   // Create the RegisterValue (std::uint16_t) from the byte array.
   return from_bytes<RegisterValue>(byte_array<2>{id_byte, voltage_byte});
}

// --------------------------------------------------------------------------
// Public Members (Max17048)
// --------------------------------------------------------------------------

auto Max17048::read_version() noexcept -> Expected<RegisterValue>
{
   return read_register_(version_register);
}

auto Max17048::read_voltage() noexcept -> Expected<std::uint32_t>
{
   // Cell voltage in millivolts (e.g. 3700 = 3.700 V).
   // Resolution: 1.25 mV (= 16 × 78.125 µV per datasheet LSB).
   // 1 LSB = 78.125µV, full 16-bit value
   // voltage_mV = raw * 78125 / 1000000
   //            = raw * 5 / 64
   return read_register_(vcell_register)
      .transform([](RegisterValue raw) { return (static_cast<std::uint32_t>(raw) * 5u) / 64u; });
}

auto Max17048::read_charge() noexcept -> Expected<ChargeState>
{
   // State of charge as a raw 16-bit value.
   //   Bits [15:8] — integer percent (0–100)
   //   Bits  [7:0] — fractional 1/256 percent
   return read_register_(soc_register)
      .transform(
         [](RegisterValue raw) -> ChargeState
         {
            auto bytes = to_bytes(raw);
            return {to_underlying(bytes[1]), to_underlying(bytes[0])};
         });
}

auto Max17048::read_precise_charge() noexcept -> Expected<float>
{
   return read_charge().transform(
      [](auto const& charge)
      {
         return static_cast<float>(charge.integer_percent) +
                static_cast<float>(charge.fractional_percent) / 256.0f;
      });
}

[[nodiscard]] auto Max17048::read_alerts() noexcept -> Expected<AlertFlags>
{
   return read_register_(status_register).transform(&AlertFlags::from_int);
}

auto Max17048::clear_alerts() noexcept -> Expected<void>
{
   // Not going to work properly.
   return write_register_(status_register, 0x0000);
}

auto Max17048::quick_start() noexcept -> Expected<void>
{
   return write_register_(mode_register, mode_quick_start);
}

auto Max17048::reset() noexcept -> Expected<void>
{
   return write_register_(command_register, command_por);
}

auto Max17048::write_voltage_alerts(VoltageAlerts voltage_alerts) noexcept -> Expected<void>
{
   auto bytes = byte_array<2>{
      static_cast<std::byte>(voltage_alerts.max / 20u),
      static_cast<std::byte>(voltage_alerts.min / 20u)};
   return write_register_(voltage_alert_register, std::bit_cast<RegisterValue>(bytes));
}

auto Max17048::read_voltage_alerts() noexcept -> Expected<VoltageAlerts>
{
   return read_register_(voltage_alert_register)
      .transform(
         [](auto raw) -> VoltageAlerts
         {
            auto bytes = to_bytes(raw);
            auto min = static_cast<std::uint16_t>(std::to_underlying(bytes[1]) * 20u);
            auto max = static_cast<std::uint16_t>(std::to_underlying(bytes[0]) * 20u);
            return {.min = min, .max = max};
         });
}

[[nodiscard]] auto Max17048::read_charge_rate() noexcept -> Expected<float>
{
   return read_register_(charge_rate_register)
      .transform([](auto raw) -> float { return static_cast<float>(raw) * 0.208f; });
}

auto Max17048::read_id() noexcept -> Expected<std::uint8_t>
{
   return read_register_(vreset_id_register)
      .transform(
         [](auto raw) -> std::uint8_t
         {
            auto bytes = to_bytes(raw);
            return static_cast<std::uint8_t>(bytes[0]);
         });
}

auto Max17048::read_vreset_id() noexcept -> Expected<VoltageResetID>
{
   return read_register_(vreset_id_register).transform(&Max17048::VoltageResetID::from_int);
}

auto Max17048::write_vreset_id(VoltageResetID const& vreset) noexcept -> Expected<void>
{
   return write_register_(vreset_id_register, Max17048::VoltageResetID::to_int(vreset));
}

auto Max17048::write_vreset_threshold(std::uint16_t voltage_mv) noexcept -> Expected<void>
{
   return read_vreset_id().and_then(
      [&](VoltageResetID&& vreset) -> Expected<void>
      {
         vreset.voltage_level = voltage_mv;
         return write_vreset_id(vreset);
      });
}

// --------------------------------------------------------------------------
// Private Members (Max17048)
// --------------------------------------------------------------------------

auto Max17048::i2c_write_(std::span<const std::byte> data, bool nostop) noexcept -> Expected<void>
{
   return i2c_controller_.write_blocking(address, data, nostop);
}

auto Max17048::i2c_read_() noexcept -> Expected<byte_array<2>>
{
   return i2c_controller_.read_blocking<2>(address);
}

auto Max17048::read_register_(std::byte reg) noexcept -> Expected<RegisterValue>
{
   return i2c_write_({std::addressof(reg), 1}, false)
      .and_then([this]() { return i2c_read_(); })
      .transform([&](auto raw) { return big_to_native(from_bytes<RegisterValue>(raw)); });
}

auto Max17048::write_register_(std::byte reg, RegisterValue value) noexcept -> Expected<void>
{
   auto tx_buffer = byte_array<3>{reg};
   to_bytes(native_to_big(value), std::span{tx_buffer}.last<2>());
   return i2c_write_(tx_buffer);
}

} // namespace picocpp::i2c
