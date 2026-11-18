/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string_view>

namespace ptl
{

/**
 * @brief Why an I2C operation failed.
 */
enum class I2cErrorCode : std::uint8_t
{
   invalid_address,          ///< The address is above 0x7F or is reserved (0x00-0x07, 0x78-0x7F)
   invalid_length,           ///< The buffer is empty; the hardware cannot send zero-byte transfers
   invalid_baudrate,         ///< The baud rate cannot be produced from the current clk_sys
   restart_address_mismatch, ///< A repeated start was requested to a different address
   address_nack,             ///< No device acknowledged the address
   data_nack,                ///< The device acknowledged its address but rejected a data byte
   arbitration_lost,         ///< Another controller took the bus
   timeout,                  ///< The deadline passed; the transfer was aborted and the bus released
   bus_stuck,                ///< The controller could not abort, so the I2C block was reset
   aborted,                  ///< The hardware aborted for another reason; see abort_source
   crc_check_failed,         ///< The data arrived but failed its CRC check; set by device drivers
};

/**
 * @brief Details of a failed I2C operation.
 */
struct I2cError
{
   /// Why the operation failed.
   I2cErrorCode code;

   /// Bytes acknowledged by the device (writes) or received from it (reads) before the failure.
   std::size_t bytes_transferred{0};

   /// The raw IC_TX_ABRT_SOURCE register when the hardware aborted, otherwise 0.
   std::uint32_t abort_source{0};
};

/**
 * @brief The result of an I2C operation.
 */
template <typename T>
using I2cExpected = std::expected<T, I2cError>;

/**
 * @brief Gets a short name for an error code, for logging.
 * @param code The error code.
 * @return The enumerator name.
 */
[[nodiscard]] constexpr auto to_string(I2cErrorCode code) noexcept -> std::string_view
{
   switch (code)
   {
   case I2cErrorCode::invalid_address:
      return "invalid_address";
   case I2cErrorCode::invalid_length:
      return "invalid_length";
   case I2cErrorCode::invalid_baudrate:
      return "invalid_baudrate";
   case I2cErrorCode::restart_address_mismatch:
      return "restart_address_mismatch";
   case I2cErrorCode::address_nack:
      return "address_nack";
   case I2cErrorCode::data_nack:
      return "data_nack";
   case I2cErrorCode::arbitration_lost:
      return "arbitration_lost";
   case I2cErrorCode::timeout:
      return "timeout";
   case I2cErrorCode::bus_stuck:
      return "bus_stuck";
   case I2cErrorCode::aborted:
      return "aborted";
   case I2cErrorCode::crc_check_failed:
      return "crc_check_failed";
   }
   return "unknown";
}

} // namespace ptl
