/**
 * @file I2c.hpp
 * @brief This file adds a modern c++ interface to hardware i2c in pico-sdk.
 * @author Devin DeLong
 * @date 2025-01-11 (yyyy-mm-dd)
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#ifndef PICO_CPP_I2C_HPP
#define PICO_CPP_I2C_HPP

#include "hardware/i2c.h"

#include <cstdint>
#include <chrono>
#include <expected>
#include <utility>
#include <span>
#include <type_traits>

namespace pico
{

  enum class I2cBaudRate : std::uint32_t
  {
    Standard    =   100'000,
    Fast        =   400'000,
    FastPlus    = 1'000'000,
    HighSpeed17 = 1'700'000,
    HighSpeed34 = 3'400'000
  };

class I2c
{
public:
  using BaudRate = I2cBaudRate;

  using expected_type = std::expected<std::size_t, pico_error_codes>;


  explicit constexpr I2c(std::size_t num)
    : i2c_{I2C_INSTANCE(num)}
  {
  };

  [[nodiscard]] constexpr auto get_num() const noexcept -> std::size_t
  {
    return I2C_NUM(i2c_);
  }


  [[nodiscard]] constexpr auto get_hardware_instance() const noexcept -> i2c_inst_t&
  {
    return *I2C_INSTANCE(get_num());
  }


  auto init(BaudRate baudrate) noexcept
  {
    return i2c_init(i2c_, std::to_underlying(baudrate));
  }


  auto deinit() noexcept -> void
  {
    i2c_deinit(i2c_);
  }


  auto set_baud_rate(BaudRate baudrate) noexcept
  {
    return i2c_set_baudrate(i2c_, std::to_underlying(baudrate));
  }


  auto write_blocking(std::uint8_t address, std::span<const std::byte> data,
                      bool nostop = false) noexcept -> expected_type
  {
    auto int_ptr = reinterpret_cast<std::uint8_t const*>(data.data());
    return to_unexpected(
      i2c_write_blocking(i2c_, address, int_ptr, data.size(), nostop)
      );
  }


  auto read_blocking(std::uint8_t address, std::span<std::byte> dest,
                     bool nostop = false) noexcept -> expected_type
  {
    auto int_ptr = reinterpret_cast<std::underlying_type_t<std::byte>*>(dest.data());
    return to_unexpected(
      i2c_read_blocking(i2c_, address, int_ptr, dest.size(), nostop));
  }


  auto write_blocking(std::uint8_t address,
                      std::span<const std::byte> data,
                      std::chrono::milliseconds timeout,
                      bool nostop = false) noexcept -> expected_type
  {
    auto int_ptr = reinterpret_cast<std::uint8_t const*>(data.data());
    return to_unexpected(
      i2c_write_blocking_until(i2c_, address, int_ptr, data.size(),
                               timeout.count(), nostop));
  }


  auto read_blocking(std::uint8_t address,
                     std::span<std::byte> dest,
                     std::chrono::milliseconds timeout,
                     bool nostop = false) noexcept -> expected_type
  {
    auto int_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
    return to_unexpected(
      i2c_read_blocking_until(i2c_, address, int_ptr, dest.size(),
                              timeout.count(), nostop));
  }


private:

  constexpr auto to_unexpected(int status) const noexcept -> expected_type
  {
    if (status < 0)
    {
      return std::unexpected(static_cast<pico_error_codes>(status));
    }
    else
    {
      return static_cast<std::size_t>(status);
    }
  }

  i2c_inst_t* i2c_;

};

  inline constinit auto I2C_0 = I2c{0};
  inline constinit auto I2C_1 = I2c{1};

}

#endif // PICO_CPP_I2C__HPP
