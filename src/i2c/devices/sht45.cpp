/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/i2c/devices/sht45.hpp"
#include "picocpp/crc.hpp"

namespace picocpp::i2c
{
// The i2c address of the device.
static constexpr auto i2c_address = std::uint8_t{0x44};

// Command codes from the datasheet.
static constexpr auto cmd_read_serial = std::byte{0x89};
static constexpr auto cmd_soft_reset = std::byte{0x94};

auto sht45::measure() noexcept -> bool
{
   auto expected_result = this->i2c_write(static_cast<std::byte>(mode_));
   return expected_result.has_value();
}

auto sht45::reset() noexcept -> bool
{
   auto expected_result = this->i2c_write(cmd_soft_reset);
   return expected_result.has_value();
}

auto sht45::read() noexcept -> std::expected<measurement, error>
{
   auto buffer = std::array<std::byte, message_size_bytes>{};
   auto expected_result = i2c_read(buffer);

   if (not expected_result.has_value())
   {
      return std::unexpected{error::i2c_message_failed};
   }

   return parse(buffer);
}

constexpr auto sht45::calc_temp(std::uint16_t value) noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 175.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          45.0f;
}

constexpr auto sht45::calc_rh(std::uint16_t value) noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 125.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          6.0f;
}

constexpr auto sht45::to_uint16(std::span<const std::byte> buffer) noexcept -> std::uint16_t
{
   return (std::to_integer<std::uint16_t>(buffer[0]) << 8) |
          std::to_integer<std::uint16_t>(buffer[1]);
}

constexpr auto sht45::parse(std::span<const std::byte> buffer) noexcept
   -> std::expected<measurement, error>
{
   // Temperature data in bytes.
   auto temp_data = buffer.subspan<0, 2>();
   auto temp_crc = buffer[2];
   // Relative humidity in bytes.
   auto rh_data = buffer.subspan<3, 2>();
   auto rh_crc = buffer[5];

   if (crc8_validate(temp_data, temp_crc) && crc8_validate(rh_data, rh_crc))
   {
      return measurement{
         .temperature = calc_temp(to_uint16(temp_data)),
         .relative_humidity = calc_rh(to_uint16(rh_data))};
   }
   else
   {
      return std::unexpected{error::crc_check_failed};
   }
}

auto sht45::i2c_write(std::byte command) noexcept -> controller::expected_type<void>
{
   using namespace std::chrono_literals;
   return i2c_controller_.write_blocking_for(i2c_address, {std::addressof(command), 1}, 10ms);
}

auto sht45::i2c_read(std::span<std::byte, message_size_bytes> buffer) noexcept
   -> controller::expected_type<void>
{
   using namespace std::chrono_literals;
   return i2c_controller_.read_blocking_for(i2c_address, buffer, 10ms);
}

} // namespace picocpp::i2c
