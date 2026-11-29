/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/platform_defs.h>
#include <hardware/regs/i2c.h>

#include <cstdint>
#include <utility>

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

/**
 * @brief The I2C block's interrupt sources. Combine them with |.
 *
 * All of them are ORed into the block's one interrupt line (I2c::irq). The values are the bits of
 * IC_INTR_MASK, IC_INTR_STAT and IC_RAW_INTR_STAT, which are the same on RP2040 and RP2350.
 */
enum class I2cInterrupt : std::uint16_t
{
   none = 0,                                               ///< No sources
   receive_underflow = I2C_IC_INTR_MASK_M_RX_UNDER_BITS,   ///< Read from an empty RX FIFO
   receive_overflow = I2C_IC_INTR_MASK_M_RX_OVER_BITS,     ///< Data arrived with the RX FIFO full
   receive = I2C_IC_INTR_MASK_M_RX_FULL_BITS,              ///< RX FIFO above its threshold
   transmit_overflow = I2C_IC_INTR_MASK_M_TX_OVER_BITS,    ///< Written to a full TX FIFO
   transmit = I2C_IC_INTR_MASK_M_TX_EMPTY_BITS,            ///< TX FIFO at or below its threshold
   read_request = I2C_IC_INTR_MASK_M_RD_REQ_BITS,          ///< Peripheral: a controller wants data
   abort = I2C_IC_INTR_MASK_M_TX_ABRT_BITS,                ///< The transfer was aborted
   receive_done = I2C_IC_INTR_MASK_M_RX_DONE_BITS,         ///< Peripheral: the controller NACKed
   activity = I2C_IC_INTR_MASK_M_ACTIVITY_BITS,            ///< The block saw bus activity
   stop_detected = I2C_IC_INTR_MASK_M_STOP_DET_BITS,       ///< A STOP was seen on the bus
   start_detected = I2C_IC_INTR_MASK_M_START_DET_BITS,     ///< A START or RESTART was seen
   general_call = I2C_IC_INTR_MASK_M_GEN_CALL_BITS,        ///< Peripheral: a general call arrived
   restart_detected = I2C_IC_INTR_MASK_M_RESTART_DET_BITS, ///< Peripheral: a RESTART addressed it
   all = receive_underflow | receive_overflow | receive | transmit_overflow | transmit |
      read_request | abort | receive_done | activity | stop_detected | start_detected |
      general_call | restart_detected, ///< Every source
};

[[nodiscard]] constexpr auto operator|(I2cInterrupt lhs, I2cInterrupt rhs) noexcept -> I2cInterrupt
{
   return static_cast<I2cInterrupt>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator&(I2cInterrupt lhs, I2cInterrupt rhs) noexcept -> I2cInterrupt
{
   return static_cast<I2cInterrupt>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

} // namespace ptl
