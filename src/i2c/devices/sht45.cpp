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

#include <utility>

namespace picocpp
{
// The I2c address of the device.
static constexpr auto I2C_ADDRESS = std::uint8_t{0x44};

// Command codes from the datasheet.
static constexpr auto CMD_MEASURE_HIGH_PRECISION = std::byte{0xFD};
static constexpr auto CMD_MEASURE_MEDIUM_PRECISION = std::byte{0xF6};
static constexpr auto CMD_MEASURE_LOW_PRECISION = std::byte{0xE0};
static constexpr auto CMD_READ_SERIAL = std::byte{0x89};
static constexpr auto CMD_SOFT_RESET = std::byte{0x94};
static constexpr auto CMD_MEASURE_HTRE_200MW_1S = std::byte{0x39};
static constexpr auto CMD_MEASURE_HTRE_200MW_100MS = std::byte{0x32};
static constexpr auto CMD_MEASURE_HTRE_110MW_1S = std::byte{0x2F};
static constexpr auto CMD_MEASURE_HTRE_110MW_100MS = std::byte{0x24};
static constexpr auto CMD_MEASURE_HTRE_20MW_1S = std::byte{0x1E};
static constexpr auto CMD_MEASURE_HTRE_20MW_100MS = std::byte{0x15};

auto sht45::measure() noexcept -> bool
{
   auto expected_result = this->i2c_write(get_measure_command());
   return expected_result.has_value();
}

auto sht45::reset() noexcept -> bool
{
   auto expected_result = this->i2c_write(CMD_SOFT_RESET);
   return expected_result.has_value();
}

auto sht45::read() noexcept -> std::expected<std::tuple<float, float>, error>
{
   auto buffer = std::array<std::byte, MESSAGE_SIZE>{std::byte{0}};
   auto expected_result = i2c_read(buffer);

   if (!expected_result.has_value())
   {
      return std::unexpected{error::I2C_MESSAGE_FAILED};
   }

   return parse(buffer);
}

constexpr auto sht45::get_measure_command() const noexcept -> std::byte
{
   switch (mode_)
   {
   case mode::HIGH_PRECISION_NOHEAT:
      return CMD_MEASURE_HIGH_PRECISION;

   case mode::MEDIUM_PRECISION_NOHEAT:
      return CMD_MEASURE_MEDIUM_PRECISION;

   case mode::LOW_PRECISION_NOHEAT:
      return CMD_MEASURE_LOW_PRECISION;

   case mode::HIGH_PRECISION_HEATER_200MW_1S:
      return CMD_MEASURE_HTRE_200MW_1S;

   case mode::HIGH_PRECISION_HEATER_200MW_100MS:
      return CMD_MEASURE_HTRE_200MW_100MS;

   case mode::HIGH_PRECISION_HEATER_110MW_1S:
      return CMD_MEASURE_HTRE_110MW_1S;

   case mode::HIGH_PRECISION_HEATER_110MW_100MS:
      return CMD_MEASURE_HTRE_110MW_100MS;

   case mode::HIGH_PRECISION_HEATER_20MW_1S:
      return CMD_MEASURE_HTRE_20MW_1S;

   case mode::HIGH_PRECISION_HEATER_20MW_100MS:
      return CMD_MEASURE_HTRE_20MW_100MS;
   }

   std::unreachable();
}

constexpr auto sht45::calc_temp(std::uint16_t value) const noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 175.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          45.0f;
}

constexpr auto sht45::calc_rh(std::uint16_t value) const noexcept -> float
{
   // Magic equation from datasheet.
   return static_cast<float>(value) * 125.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
          6.0f;
}

constexpr auto sht45::to_uint16(std::span<const std::byte> buffer) const noexcept -> std::uint16_t
{
   return (std::to_integer<std::uint16_t>(buffer[0]) << 8) |
          std::to_integer<std::uint16_t>(buffer[1]);
}

constexpr auto sht45::parse(std::span<const std::byte> buffer) const noexcept
   -> std::expected<std::tuple<float, float>, error>
{
   auto temp_span = buffer.subspan<0, 2>();
   auto rh_span = buffer.subspan<3, 2>();

   if (picocpp::crc8_validate(temp_span, buffer[2]) && picocpp::crc8_validate(rh_span, buffer[5]))
   {
      return std::make_tuple(calc_temp(to_uint16(temp_span)), calc_rh(to_uint16(rh_span)));
   }
   else
   {
      return std::unexpected{error::CRC_CHECK_FAILED};
   }
}

auto sht45::i2c_write(std::byte command) -> picocpp::i2c::controller::result_type
{
   return i2c_.write_blocking(I2C_ADDRESS, {std::addressof(command), 1});
}

auto sht45::i2c_read(std::span<std::byte, MESSAGE_SIZE> buffer)
   -> picocpp::i2c::controller::result_type
{
   return i2c_.read_blocking(I2C_ADDRESS, buffer);
}

} // namespace picocpp
