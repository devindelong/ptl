/**
 * @file Gpio.hpp
 * @brief This file adds a modern c++ interface to hardware gpio in pico-sdk.
 * @author Devin DeLong
 * @date 2025-01-11 (yyyy-mm-dd)
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#include "pico/crc.hpp"
#include "pico/hardware/i2c/Sht45.hpp"

#include <utility>

namespace pico
{
  // The I2c address of the device.
  static constexpr auto _I2C_ADDRESS = std::uint8_t{0x44};

  // Command codes from the datasheet.
  static constexpr auto _CMD_MEASURE_HIGH_PRECISION   = std::byte{0xFD};
  static constexpr auto _CMD_MEASURE_MEDIUM_PRECISION = std::byte{0xF6};
  static constexpr auto _CMD_MEASURE_LOW_PRECISION    = std::byte{0xE0};
  static constexpr auto _CMD_READ_SERIAL              = std::byte{0x89};
  static constexpr auto _CMD_SOFT_RESET               = std::byte{0x94};
  static constexpr auto _CMD_MEASURE_HTRE_200MW_1S    = std::byte{0x39};
  static constexpr auto _CMD_MEASURE_HTRE_200MW_100MS = std::byte{0x32};
  static constexpr auto _CMD_MEASURE_HTRE_110MW_1S    = std::byte{0x2F};
  static constexpr auto _CMD_MEASURE_HTRE_110MW_100MS = std::byte{0x24};
  static constexpr auto _CMD_MEASURE_HTRE_20MW_1S     = std::byte{0x1E};
  static constexpr auto _CMD_MEASURE_HTRE_20MW_100MS  = std::byte{0x15};


  constexpr auto Sht45::set_mode(Mode mode) noexcept -> void
  {
    _mode = mode;
  }


  constexpr auto Sht45::get_mode() const noexcept -> Mode
  {
    return _mode;
  }


  auto Sht45::measure() noexcept -> bool
  {
    auto expected_result = this->i2c_write(get_measure_command());
    return expected_result.has_value();
  }


  auto Sht45::reset() noexcept -> bool
  {
    auto expected_result = this->i2c_write(_CMD_SOFT_RESET);
    return expected_result.has_value();
  }


  auto Sht45::read() noexcept -> std::expected<std::tuple<float, float>, Error>
  {
    auto buffer = std::array<std::byte, MSG_SIZE>{std::byte{0}};
    auto expected_result = i2c_read(buffer);

    if (!expected_result.has_value())
    {
      return std::unexpected{Error::I2C_MESSAGE_FAILED};
    }

    return parse(buffer);
  }


  constexpr auto Sht45::get_measure_command() const noexcept -> std::byte
  {
    switch (_mode)
    {
      case Mode::HIGH_PRECISION_NOHEAT:
        return _CMD_MEASURE_HIGH_PRECISION;

      case Mode::MEDIUM_PRECISION_NOHEAT:
        return _CMD_MEASURE_MEDIUM_PRECISION;

      case Mode::LOW_PRECISION_NOHEAT:
        return _CMD_MEASURE_LOW_PRECISION;

      case Mode::HIGH_PRECISION_HEATER_200MW_1S:
        return _CMD_MEASURE_HTRE_200MW_1S;

      case Mode::HIGH_PRECISION_HEATER_200MW_100MS:
        return _CMD_MEASURE_HTRE_200MW_100MS;

      case Mode::HIGH_PRECISION_HEATER_110MW_1S:
        return _CMD_MEASURE_HTRE_110MW_1S;

      case Mode::HIGH_PRECISION_HEATER_110MW_100MS:
        return _CMD_MEASURE_HTRE_110MW_100MS;

      case Mode::HIGH_PRECISION_HEATER_20MW_1S:
        return _CMD_MEASURE_HTRE_20MW_1S;

      case Mode::HIGH_PRECISION_HEATER_20MW_100MS:
        return _CMD_MEASURE_HTRE_20MW_100MS;
    }

    std::unreachable();
  }


  constexpr auto Sht45::calc_temp(std::uint16_t value) const noexcept -> float
  {
    // Magic equation from datasheet.
    return static_cast<float>(value) * 175.0f /
      (std::numeric_limits<std::uint16_t>::max() - 1) - 45.0f;
  }


  constexpr auto Sht45::calc_rh(std::uint16_t value) const noexcept -> float
  {
    // Magic equation from datasheet.
    return static_cast<float>(value) * 125.0f /
      (std::numeric_limits<std::uint16_t>::max() - 1) - 6.0f;
  }


  constexpr auto Sht45::to_uint16(std::span<const std::byte> buffer) const noexcept
    -> std::uint16_t
  {
    return (std::to_integer<std::uint16_t>(buffer[0]) << 8) |
      std::to_integer<std::uint16_t>(buffer[1]);
  }


  constexpr auto Sht45::parse(std::span<const std::byte> buffer) const noexcept
    -> std::expected<std::tuple<float, float>, Error>
  {
    auto temp_span = buffer.subspan<0, 2>();
    auto rh_span = buffer.subspan<3, 2>();

    if (pico::crc8_validate(temp_span, buffer[2]) &&
        pico::crc8_validate(rh_span, buffer[5]))
    {
      return std::make_tuple(calc_temp(to_uint16(temp_span)),
                             calc_rh(to_uint16(rh_span)));
    }
    else
    {
      return std::unexpected{Error::CRC_CHECK_FAILED};
    }
  }


  auto Sht45::i2c_write(std::byte command) -> pico::I2c::expected_type
  {
    return _i2c.write_blocking(_I2C_ADDRESS, {std::addressof(command), 1});
  }


  auto Sht45::i2c_read(std::span<std::byte, MSG_SIZE> buffer)
    -> pico::I2c::expected_type
  {
    return _i2c.read_blocking(_I2C_ADDRESS, buffer);
  }

} // namespace pico
