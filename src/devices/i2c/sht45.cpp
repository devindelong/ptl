/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/devices/i2c/sht45.hpp"
#include "ptl/bit.hpp"
#include "ptl/crc.hpp"
#include "ptl/endian.hpp"

namespace ptl::devices::i2c
{

// Command codes from the datasheet.
static constexpr auto cmd_read_serial = std::byte{0x89};
static constexpr auto cmd_soft_reset = std::byte{0x94};

auto Sht45::measure() noexcept -> bool
{
   auto expected_result = this->i2c_write(static_cast<std::byte>(mode_));
   return expected_result.has_value();
}

auto Sht45::reset() noexcept -> bool
{
   auto expected_result = this->i2c_write(cmd_soft_reset);
   return expected_result.has_value();
}

auto Sht45::read() noexcept -> std::expected<Measurement, Error>
{
   auto buffer = std::array<std::byte, message_size_bytes>{};
   auto expected_result = i2c_read(buffer);

   if (not expected_result.has_value())
   {
      return std::unexpected{Error::i2c_message_failed};
   }

   return parse(buffer);
}

constexpr auto Sht45::calc_temp(std::uint16_t value) noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 175.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          45.0f;
}

constexpr auto Sht45::calc_rh(std::uint16_t value) noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 125.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          6.0f;
}

constexpr auto Sht45::parse(std::span<const std::byte> buffer) noexcept
   -> std::expected<Measurement, Error>
{
   // Temperature data in bytes.
   auto temp_data = buffer.subspan<0, 2>();
   auto temp_crc = buffer[2];
   // Relative humidity in bytes.
   auto rh_data = buffer.subspan<3, 2>();
   auto rh_crc = buffer[5];

   if (crc8_validate(temp_data, temp_crc) && crc8_validate(rh_data, rh_crc))
   {
      return Measurement{
         .temperature = calc_temp(big_to_native(from_bytes<std::uint16_t>(temp_data))),
         .relative_humidity = calc_rh(big_to_native(from_bytes<std::uint16_t>(rh_data)))};
   }
   else
   {
      return std::unexpected{Error::crc_check_failed};
   }
}

auto Sht45::i2c_write(std::byte command) noexcept -> ptl::i2c::Controller::Expected<void>
{
   using namespace std::chrono_literals;
   return i2c_controller_.write_blocking_for(address, {std::addressof(command), 1}, 10ms);
}

auto Sht45::i2c_read(std::span<std::byte, message_size_bytes> buffer) noexcept
   -> ptl::i2c::Controller::Expected<void>
{
   using namespace std::chrono_literals;
   return i2c_controller_.read_blocking_for(address, buffer, 10ms);
}

} // namespace ptl::devices::i2c
