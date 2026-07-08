/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/i2c/controller.hpp"

#include <pico/error.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace picocpp::i2c
{
/**
 * @brief A class for interfacing with a MAX17048 battery monitor IC over i2c.
 */
class max17048
{
   /**
    * @brief Alias for the register type.
    */
   using register_value_type = std::uint16_t;

 public:
   /**
    * @brief The 7-bit i2c address of the device.
    */
   static constexpr auto address = std::uint8_t{0x36};

   /**
    * @brief Struct representing the percent charge of the battery.
    *
    * Decoded from the MAX17048 SOC register: bits [15:8] are the integer
    * percent, bits [7:0] are the fractional 1/256 percent.
    */
   struct state_of_charge
   {
      std::uint8_t integer_percent;    ///< Integer percent charge (0-100)
      std::uint8_t fractional_percent; ///< Fractional percent charge (1/256 units)
   };

   /**
    * @brief Struct for the alert status.
    *
    * Table 1. Alert Interrupt Summary
    *
    * | Alert Function  | Where Configured  | Indicator Bit |
    * |-----------------|-------------------|---------------|
    * | Low SOC         | CONFIG.ATHD       | STATUS.HD     |
    * | SOC 1% change   | CONFIG.ALSC       | STATUS.SC     |
    * | Reset           | VRESET, STATUS.RI | STATUS.VR     |
    * | Overvoltage     | VALRT.MAX         | STATUS.VH     |
    * | Undervoltage    | VALRT.MIN         | STATUS.VL     |
    *
    **/
   struct alert_flags
   {
      bool reset_indicator; ///< RI - device experienced a power-on reset
      bool voltage_high;    ///< VH - VCELL exceeded VALRT.MAX
      bool voltage_low;     ///< VL - VCELL fell below VALRT.MIN
      bool voltage_reset;   ///< VR - VCELL fell below VRESET threshold
      bool soc_low;         ///< HD - SOC fell below alert threshold (ATHD)
      bool soc_change;      ///< SC - SOC changed by ≥1% (when ALSC is set)

      /**
       * @brief Constructs an alert_flag struct from the STATUS register value.
       *
       * This function assumes that the 16-bit integral value read from the STATUS register has been
       * converted to litle endian format.
       *
       * @param raw STATUS register value in little endian format.
       *
       * @return A new alert_flags struct.
       */
      [[nodiscard]] static auto from_int(register_value_type raw) noexcept -> alert_flags;
   };

   /**
    * @brief A type that holds a value on success or an i2c transaction error on failure.
    */
   template <typename T>
   using expected_type = controller::expected_type<T>;

   /**
    * @brief Constructs with an i2c device controller object.
    *
    * @param i2c The I2C device to communicate over.
    */
   explicit max17048(controller i2c) : i2c_controller_{std::move(i2c)} {}

   /**
    * @brief Reads the IC production version (typically 0x0011 or 0x0012).
    *
    * Useful to confirm the device is present and responding.
    *
    * @return The IC version on success, otherwise an error describing why the read failed.
    */
   [[nodiscard]] auto read_version() noexcept -> expected_type<register_value_type>;

   /**
    * @brief Reads the cell voltage in millivolts.
    *
    * @return The cell voltage on success, otherwise an error describing why the read failed.
    */
   [[nodiscard]] auto read_voltage() noexcept -> expected_type<std::uint32_t>;

   /**
    * @brief Reads the cell charge as a percentage.
    *
    * This reads the charge percentage as two separate components in the state_of_charge struct: a
    * whole number percentage from 0-100 and a fractional percentage that is in units of 1/256.
    *
    * @return The cell charge on success, otherwise an error describing why the read failed.
    */
   [[nodiscard]] auto read_charge() noexcept -> expected_type<state_of_charge>;

   /**
    * @brief Reads the cell charge as a percentage.
    *
    * This reads the two separate charge components from read_charge() and combines both into a
    * single floating point value.
    *
    * @return The cell charge on success, otherwise an error describing why the read failed.
    */
   [[nodiscard]] auto read_precise_charge() noexcept -> expected_type<float>;

   /**
    * @brief Reads the STATUS register and decodes its alert flags.
    *
    * @return The alert flags on success, otherwise an error describing why the read failed.
    */
   [[nodiscard]] auto read_alerts() noexcept -> expected_type<alert_flags>;

   /**
    * @brief Clears all alert flags and the reset indicator in the STATUS register.
    *
    * Call this after processing alerts to de-assert the ALRT pin.
    *
    * @return An empty std::expected on success, otherwise an error describing why the write failed.
    */
   auto clear_alerts() noexcept -> expected_type<void>;

   /**
    * @brief Sends a quick-start command to the device.
    *
    * This forces the IC to restart the fuel-gauge algorithm from an open-circuit voltage
    * measurement. Causes a brief SOC discontinuity. Use only when the cell is relaxed.
    *
    * @return An empty std::expected on success, otherwise an error describing why the write failed.
    */
   auto quick_start() noexcept -> expected_type<void>;

   /**
    * @brief Sends a power-on-reset command. The device reloads all OTP registers.
    *
    * @return An empty std::expected on success, otherwise an error describing why the write failed.
    */
   auto reset() noexcept -> expected_type<void>;

 private:
   /**
    * @brief Writes an array of bytes to the device.
    *
    * @param data An array of data to write to the device.
    * @param nostop If true, signals that no stop bit should be sent and the next transaction should
    * begin with a restart. If false, signals that a stop bit should be sent followed by a start.
    *
    * @return An empty std::expected on success, otherwise an error describing why the write failed.
    */
   auto i2c_write_(std::span<const std::byte> data, bool nostop = false) noexcept
      -> expected_type<void>;

   /**
    * @brief Reads a register value from the device.
    *
    * This should directly follow a call to i2c_write().
    *
    * @return The register value on success, otherwise an error describing why the read failed.
    */
   auto i2c_read_() noexcept -> expected_type<register_value_type>;

   /**
    * @brief Reads a register value.
    *
    * @param reg The register to read from.
    *
    * @return The register value on success, otherwise an error describing why the read failed.
    */
   auto read_register_(std::byte reg) noexcept -> expected_type<register_value_type>;

   /**
    * @brief Writes a register value.
    *
    * @param reg The register to write to.
    * @param value The data to write to the register.
    *
    * @return An empty std::expected on success, otherwise an error describing why the write failed.
    */
   [[nodiscard]] auto write_register_(std::byte reg, register_value_type value) noexcept
      -> expected_type<void>;

   // The i2c controller.
   controller i2c_controller_;
};

} // namespace picocpp::i2c
