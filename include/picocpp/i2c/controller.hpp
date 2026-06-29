/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <hardware/i2c.h>

#include <chrono>
#include <cstdint>
#include <expected>
#include <span>
#include <utility>

namespace picocpp::i2c
{

enum class baud_rate : std::uint32_t
{
   standard = 100'000,
   fast = 400'000,
   fast_plus = 1'000'000,
};

constexpr auto instance_from(std::size_t i2c_num) noexcept -> i2c_inst_t*
{
   assert(i2c_num == 0 || i2c_num == 1);
   return I2C_INSTANCE(i2c_num);
}

constexpr auto index_from(i2c_inst_t* i2c_object) noexcept -> std::size_t
{
   assert(i2c_object == i2c0 || i2c_object == i2c1);
   return I2C_NUM(i2c_object);
}

class controller
{
 public:
   using result_type = std::expected<std::size_t, pico_error_codes>;

   /**
    * @brief Construct from an i2c number.
    * @param i2c_num The i2c number.
    */
   explicit constexpr controller(std::size_t i2c_num) : i2c_instance_{instance_from(i2c_num)} {};

   /**
    * @brief Get the i2c number.
    * @return The i2c number.
    */
   [[nodiscard]] constexpr auto get_index() const noexcept -> std::size_t
   {
      return index_from(i2c_instance_);
   }

   /**
    * @brief Get the i2c hardware instance.
    * @return The hardware instance of type i2c_inst_t.
    */
   [[nodiscard]] constexpr auto get_hardware_instance() const noexcept -> i2c_inst_t*
   {
      return i2c_instance_;
   }

   /**
    * @brief Initialize he i2c device with a specific baud rate.
    * @param baud_rate The baud rate.
    */
   auto init(baud_rate speed) noexcept
   {
      return i2c_init(i2c_instance_, std::to_underlying(speed));
   }

   /**
    * @brief Disables the i2c hardware device.
    */
   auto deinit() noexcept -> void { i2c_deinit(i2c_instance_); }

   /**
    * @brief Sets the baud rate as close as possible to the desired baud rate.
    * @param baud_rate The desired baud rate.
    */
   auto set_baud_rate(baud_rate speed) noexcept
   {
      return i2c_set_baudrate(i2c_instance_, std::to_underlying(speed));
   }

   // Blocking functions ---------------------------------------------------------------------------

   /**
    * @brief Attempt to write data to an i2c device.
    *
    * @param address The 7-bit address of the device to write to.
    * @param data The data to send to the device.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes written on success, otherwise PICO_ERROR_GENERIC on failure.
    */
   auto write_blocking(
      std::uint8_t address, std::span<const std::byte> data, bool nostop = false) noexcept
      -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t const*>(data.data());
      return to_unexpected(
         i2c_write_blocking(i2c_instance_, address, data_ptr, data.size(), nostop));
   }

   /**
    * @brief Attempt to read data from an i2c device.
    *
    * @param address The 7-bit address of the device to write to.
    * @param dest The data to write the respose to.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes read on success, otherwise PICO_ERROR_GENERIC on failure.
    */
   auto read_blocking(std::uint8_t address, std::span<std::byte> dest, bool nostop = false) noexcept
      -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
      return to_unexpected(
         i2c_read_blocking(i2c_instance_, address, data_ptr, dest.size(), nostop));
   }

   // Blocking timed deadline functions ------------------------------------------------------------

   /**
    * @brief Attempt to write data to an i2c device until an absolute time.
    *
    * Error code returns values are
    * - PICO_ERROR_GENERIC if the device was not acknowledged.
    * - PICO_ERROR_TIMEOUT if a timout occurs.
    *
    * @param address The 7-bit address of the device to write to.
    * @param data The data to send to the device.
    * @param time_point An absolute time to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes written on success, otherwise an error code on failure.
    */
   template <typename Clock, typename Duration>
   auto write_blocking_until(
      std::uint8_t address,
      std::span<const std::byte> data,
      std::chrono::time_point<Clock, Duration> time_point,
      bool nostop = false) noexcept -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t const*>(data.data());
      auto time_point_us = std::chrono::time_point_cast<std::chrono::microseconds>(time_point);
      auto status = i2c_write_blocking_until(
         i2c_instance_, address, data_ptr, data.size(), nostop,
         time_point_us.time_since_epoch().count());
      return to_unexpected(status);
   }

   /**
    * @brief Attempt to read data from an i2c device until an absolute time.
    *
    * Error code returns values are
    * - PICO_ERROR_GENERIC if the device was not acknowledged.
    * - PICO_ERROR_TIMEOUT if a timout occurs.
    *
    * @param address The 7-bit address of the device to write to.
    * @param dest The data to write the respose to.
    * @param time_point An absolute time to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes read on success, otherwise an error code on failure.
    */
   template <typename Clock, typename Duration>
   auto read_blocking_until(
      std::uint8_t address,
      std::span<std::byte> dest,
      std::chrono::time_point<Clock, Duration> time_point,
      bool nostop = false) noexcept -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
      auto time_point_us = std::chrono::time_point_cast<std::chrono::microseconds>(time_point);
      auto status = i2c_read_blocking_until(
         i2c_instance_, address, data_ptr, dest.size(), nostop,
         time_point_us.time_since_epoch().count());
      return to_unexpected(status);
   }

   // Blocking timeout functions -------------------------------------------------------------------

   /**
    * @brief Attempt to write data to an i2c device for a relative time duration.
    *
    * Error code returns values are
    * - PICO_ERROR_GENERIC if the device was not acknowledged.
    * - PICO_ERROR_TIMEOUT if a timout occurs.
    *
    * @param address The 7-bit address of the device to write to.
    * @param data The data to send to the device.
    * @param timeout A relative time duration to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes written on success, otherwise an error code on failure.
    */
   template <typename Rep, typename Period>
   auto write_blocking_for(
      std::uint8_t address,
      std::span<const std::byte> data,
      std::chrono::duration<Rep, Period> timeout,
      bool nostop = false) noexcept -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t const*>(data.data());
      auto timeout_us = std::chrono::duration_cast<std::chrono::microseconds>(timeout);
      auto status = i2c_write_timeout_us(
         i2c_instance_, address, data_ptr, data.size(), nostop, timeout_us.count());
      return to_unexpected(status);
   }

   /**
    * @brief Attempt to read data from an i2c device for a relative time duration.
    *
    * Error code returns values are
    * - PICO_ERROR_GENERIC if the device was not acknowledged.
    * - PICO_ERROR_TIMEOUT if a timout occurs.
    *
    * @param address The 7-bit address of the device to read from.
    * @param dest The data to write the respose to.
    * @param timeout A relative time duration to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return The number of bytes read on success, otherwise an error code on failure.
    */
   template <typename Rep, typename Period>
   auto read_blocking_for(
      std::uint8_t address,
      std::span<std::byte> dest,
      std::chrono::duration<Rep, Period> timeout,
      bool nostop = false) noexcept -> result_type
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
      auto timeout_us = std::chrono::duration_cast<std::chrono::microseconds>(timeout);
      auto status = i2c_read_timeout_us(
         i2c_instance_, address, data_ptr, dest.size(), nostop, timeout_us.count());
      return to_unexpected(status);
   }

 private:
   /**
    * @brief Utility to convert return codes to std::unexpected.
    * @param status Pico SDK integral return status code.
    * @return For an error code, std::unexpected, otherwise std::expected.
    */
   constexpr auto to_unexpected(int status) const noexcept -> result_type
   {
      if (status < 0)
      {
         return std::unexpected{static_cast<pico_error_codes>(status)};
      }
      else
      {
         return static_cast<std::size_t>(status);
      }
   }

   i2c_inst_t* i2c_instance_;
};

inline constinit auto controller_0 = controller{0};
inline constinit auto controller_1 = controller{1};

} // namespace picocpp::i2c
