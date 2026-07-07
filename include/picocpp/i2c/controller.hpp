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

#include "picocpp/chrono.hpp"

#include <chrono>
#include <cstdint>
#include <expected>
#include <pico/error.h>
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

/**
 * @brief
 */
enum class transfer_error
{
   device_not_found,
   timed_out,
   incomplete_transfer,
   unknown
};

class controller
{
 public:
   template <std::size_t N>
   using byte_array = std::array<std::byte, N>;

   template <typename T>
   using expected_type = std::expected<T, transfer_error>;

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
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto write_blocking(
      std::uint8_t address, std::span<const std::byte> source, bool nostop = false) noexcept
      -> expected_type<void>
   {
      auto data_ptr = reinterpret_cast<std::uint8_t const*>(source.data());
      auto status = i2c_write_blocking(i2c_instance_, address, data_ptr, source.size(), nostop);
      return to_unexpected(status, source.size());
   }

   /**
    * @brief Attempt to read data from an i2c device.
    *
    * @param address The 7-bit address of the device to write to.
    * @param dest The data to write the respose to.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto read_blocking(std::uint8_t address, std::span<std::byte> dest, bool nostop = false) noexcept
      -> expected_type<void>
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
      auto status = i2c_read_blocking(i2c_instance_, address, data_ptr, dest.size(), nostop);
      return to_unexpected(status, dest.size());
   }

   /**
    * @brief Attempt to read data from an i2c device.
    *
    * @tparam NumBytes he number of bytes to read.
    *
    * @param address The 7-bit address of the device to write to.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted with a byte array on success, otherwise an unexpected.
    */
   template <std::size_t NumBytes>
   auto read_blocking(std::uint8_t address, bool nostop = false) noexcept
      -> expected_type<byte_array<NumBytes>>
   {
      auto dest = byte_array<NumBytes>{};
      return read_blocking(address, dest, nostop)
         .and_then([&dest]() { return expected_type<byte_array<NumBytes>>{dest}; });
   }

   // Blocking timed deadline functions ------------------------------------------------------------

   /**
    * @brief Attempt to write data to an i2c device until an absolute time.
    *
    * @param address The 7-bit address of the device to write to.
    * @param data The data to send to the device.
    * @param time_point An absolute time to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto write_blocking_until(
      std::uint8_t address,
      std::span<const std::byte> source,
      chrono::chrono_time_point auto time_point,
      bool nostop = false) -> expected_type<void>
   {
      auto source_ptr = reinterpret_cast<std::uint8_t const*>(source.data());

      // Do the write with the pico-sdk for now.
      auto status = i2c_write_blocking_until(
         i2c_instance_, address, source_ptr, source.size(), nostop, to_microseconds(time_point));

      // Convert the pico-sdk error to std::expected.
      return to_unexpected(status, source.size());
   }

   /**
    * @brief Attempt to read data from an i2c device until an absolute time.
    *
    * @param address The 7-bit address of the device to write to.
    * @param dest The data to write the respose to.
    * @param time_point An absolute time to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On
    * the next transfer, a restart is used instead of a start.
    *
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto read_blocking_until(
      std::uint8_t address,
      std::span<std::byte> dest,
      chrono::chrono_time_point auto time_point,
      bool nostop = false) -> expected_type<void>
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());

      // Do the read with the pico-sdk for now.
      auto status = i2c_read_blocking_until(
         i2c_instance_, address, data_ptr, dest.size(), nostop, to_microseconds(time_point));

      // Convert the pico-sdk error to std::expected
      return to_unexpected(status, dest.size());
   }

   /**
    * @brief Attempt to read data from an i2c device until an absolute time.
    *
    * @tparam NumBytes The number of bytes to read.
    *
    * @param address The 7-bit address of the device to write to.
    * @param time_point An absolute time to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On
    * the next transfer, a restart is used instead of a start.
    *
    * @return An expeceted with a byte array on success, otherwise an unexpected.
    */
   template <std::size_t NumBytes>
   auto read_blocking_until(
      std::uint8_t address, chrono::chrono_time_point auto time_point, bool nostop = false)
      -> expected_type<byte_array<NumBytes>>
   {
      auto dest = byte_array<NumBytes>{};
      return read_blocking_until(address, to_microseconds(time_point), dest, nostop)
         .and_then([&dest]() { return expected_type<byte_array<NumBytes>>{dest}; });
   }

   // Blocking timeout functions -------------------------------------------------------------------

   /**
    * @brief Attempt to write data to an i2c device for a relative time duration.
    *
    * @param address The 7-bit address of the device to write to.
    * @param data The data to send to the device.
    * @param timeout A relative time duration to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto write_blocking_for(
      std::uint8_t address,
      std::span<const std::byte> source,
      chrono::chrono_duration auto timeout,
      bool nostop = false) noexcept -> expected_type<void>
   {
      auto data_ptr = reinterpret_cast<std::uint8_t const*>(source.data());
      auto status = i2c_write_timeout_us(
         i2c_instance_, address, data_ptr, source.size(), nostop, to_microseconds(timeout));
      return to_unexpected(status, source.size());
   }

   /**
    * @brief Attempt to read data from an i2c device for a relative time duration.
    *
    * @param address The 7-bit address of the device to read from.
    * @param dest The data to write the respose to.
    * @param timeout A relative time duration to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted on success, otherwise an unexpected.
    */
   auto read_blocking_for(
      std::uint8_t address,
      std::span<std::byte> dest,
      chrono::chrono_duration auto timeout,
      bool nostop = false) noexcept -> expected_type<void>
   {
      auto data_ptr = reinterpret_cast<std::uint8_t*>(dest.data());
      auto status = i2c_read_timeout_us(
         i2c_instance_, address, data_ptr, dest.size(), nostop, to_microseconds(timeout));
      return to_unexpected(status, dest.size());
   }

   /**
    * @brief Attempt to read data from an i2c device for a relative time duration.
    *
    * @tparam NumBytes The number of bytes to read.
    *
    * @param address The 7-bit address of the device to read from.
    * @param timeout A relative time duration to wait for the transfer to complete.
    * @param nostop If true, master retains control of the bus, and a stop bit is not sent. On the
    * next transfer, a restart is used instead of a start.
    *
    * @return An expeceted with a byte array on success, otherwise an unexpected.
    */
   template <std::size_t NumBytes>
   auto read_blocking_for(
      std::uint8_t address, chrono::chrono_duration auto timeout, bool nostop = false)
      -> expected_type<byte_array<NumBytes>>
   {
      auto dest = byte_array<NumBytes>{};
      return read_blocking_for(address, to_microseconds(timeout), dest, nostop)
         .and_then([&dest]() { return expected_type<byte_array<NumBytes>>{dest}; });
   }

 private:
   /**
    * @brief Gets the pico-sdk i2c object  pointer from the i2c index.
    */
   static constexpr auto instance_from(std::size_t i2c_num) noexcept -> i2c_inst_t*
   {
      assert(i2c_num == 0 || i2c_num == 1);
      return I2C_INSTANCE(i2c_num);
   }

   /**
    * @brief Gets the index from the pico-sdk i2c object pointer.
    */
   static constexpr auto index_from(i2c_inst_t* i2c_object) noexcept -> std::size_t
   {
      assert(i2c_object == i2c0 || i2c_object == i2c1);
      return I2C_NUM(i2c_object);
   }

   /**
    * @brief Converts the pico-sdk error to a library-local erorr type.
    */
   static constexpr auto convert_sdk_error(pico_error_codes sdk_error) noexcept -> transfer_error
   {
      switch (sdk_error)
      {
      case PICO_ERROR_GENERIC:
         return transfer_error::device_not_found;
      case PICO_ERROR_TIMEOUT:
         return transfer_error::timed_out;
      default:
         return transfer_error::unknown;
      }
   }

   /**
    * @brief Utility to convert return codes to std::unexpected.
    * @param status Pico SDK integral return status code.
    * @return For an error code, std::unexpected, otherwise std::expected.
    */
   [[nodiscard]] static constexpr auto
   to_unexpected(int status, std::size_t num_bytes_read_or_written) noexcept -> expected_type<void>
   {
      // Return the usual pico-sdk error code.
      if (status < 0)
      {
         return std::unexpected{convert_sdk_error(static_cast<pico_error_codes>(status))};
      }

      // Return an incomplete transfer error code instead of the number of bytes written.
      if (status < num_bytes_read_or_written)
      {
         return std::unexpected{transfer_error::incomplete_transfer};
      }

      return {};
   }

   /**
    * @brief Converts a chrono time point to microsecond ticks since epoch.
    */
   [[nodiscard]] auto to_microseconds(chrono::chrono_time_point auto time_point)
   {
      auto time_point_us = std::chrono::time_point_cast<std::chrono::microseconds>(time_point);
      return time_point_us.time_since_epoch().count();
   }

   /**
    * @brief Converts a chrono duration to microsecond ticks.
    */
   [[nodiscard]] auto to_microseconds(chrono::chrono_duration auto duration)
   {
      return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
   }

   i2c_inst_t* i2c_instance_;
};

inline constinit auto controller_0 = controller{0};
inline constinit auto controller_1 = controller{1};

} // namespace picocpp::i2c
