/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <cstdint>

namespace ptl
{

/**
 * @brief The role an I2C block plays on the bus.
 */
enum class I2cMode : std::uint8_t
{
   controller, ///< Master
   peripheral  ///< Slave
};

/**
 * @brief How a controller transfer begins.
 */
enum class I2cBegin : bool
{
   start,  ///< Send a START, addressing a new device
   restart ///< Send a repeated START, continuing a held transfer to the same device
};

/**
 * @brief How a controller transfer ends.
 */
enum class I2cEnd : bool
{
   stop, ///< Send a STOP and release the bus
   hold  ///< Keep the bus for a repeated START
};

/**
 * @brief The I2C bus speeds. Each value is the fastest SCL frequency of that speed, in Hz.
 */
enum class I2cSpeed : std::uint32_t
{
   standard = 100'000,
   fast = 400'000,
   fast_plus = 1'000'000,
};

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

} // namespace ptl
