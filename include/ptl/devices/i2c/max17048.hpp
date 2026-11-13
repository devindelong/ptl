/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/i2c/controller.hpp"

#include <pico/error.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace ptl::devices::i2c
{
/**
 * @brief A class for interfacing with a MAX17048 battery monitor IC over i2c.
 */
class Max17048
{
   /**
    * @brief Alias for the register type.
    */
   using RegisterValue = std::uint16_t;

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
   struct ChargeState
   {
      std::uint8_t integer_percent;    ///< Integer percent charge (0-100)
      std::uint8_t fractional_percent; ///< Fractional percent charge (1/256 units)
   };

   /**
    * @brief Voltage alert levels
    *
    * This register is divided into two thresholds: Voltage alert maximum (VALRT.MAX) and minimum
    * (VALRT. MIN). Both registers have 1 LSb = 20mV. The IC alerts while VCELL > VALRT.MAX or VCELL
    * < VALRT.MIN.
    *
    * The default voltage alert levels are MIN = 0mV, MAX = 5100mV
    */
   struct VoltageAlerts
   {
      std::uint16_t min; ///< Min voltage alert level in mV
      std::uint16_t max; ///< Max voltage alert level in mV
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
   struct AlertFlags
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
       * @return A new AlertFlags struct.
       */
      [[nodiscard]] static auto from_int(RegisterValue raw) noexcept -> AlertFlags;
   };

   /**
    * @brief This register is ridiculous with a bunch of unrelated junk piled in.
    */
   class VoltageResetID
   {
      // Units are in 40mV per raw integral unit.
      static constexpr auto mv_units = std::uint16_t{40};

      // Min and max values from the datasheet
      static constexpr auto min_voltage_mv = std::uint16_t{2280};
      static constexpr auto max_voltage_mv = std::uint16_t{3480};

    public:
      std::uint16_t voltage_level;    ///< Reset voltage in mV.
      std::uint8_t id;                ///< Unique ID for the specific IC.
      bool disable_analog_comparator; ///< Set to disable the analog comparator.

      /**
       * @brief Constructs a VoltageResetID from a raw register value.
       *
       * @param raw The integral register value after endian conversion.
       * @return A new VoltageResetID.
       */
      [[nodiscard]] static auto from_int(RegisterValue raw) noexcept -> VoltageResetID;

      /**
       * @brief Constructs a raw register value from a VoltageResetID.
       *
       * @param vreset The VoltageResetID.
       * @return A raw register value.
       */
      [[nodiscard]] static auto to_int(VoltageResetID const& vreset) noexcept -> RegisterValue;

    private:
      /**
       * @brief Clamps the voltage to min and max values from the datasheet in mV units.
       *
       * @param input_voltage_mv The voltage in mV to clamp.
       * @return The clamped voltage value.
       */
      [[nodiscard]] static auto clamp_voltage(std::uint16_t input_voltage_mv) noexcept
         -> std::uint16_t;
   };

   /**
    * @brief A type that holds a value on success or an i2c transaction error on failure.
    */
   template <typename T>
   using Expected = ptl::i2c::Controller::Expected<T>;

   /**
    * @brief Constructs with an i2c device Controller object.
    *
    * @param i2c The I2C device to communicate over.
    */
   explicit Max17048(ptl::i2c::Controller i2c) : i2c_controller_{std::move(i2c)} {}

   /**
    * @brief Reads the IC production version (typically 0x0011 or 0x0012).
    *
    * Useful to confirm the device is present and responding.
    *
    * @return The IC version on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_version() noexcept -> Expected<RegisterValue>;

   /**
    * @brief Reads the cell voltage in millivolts.
    *
    * @return The cell voltage on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_voltage() noexcept -> Expected<std::uint32_t>;

   /**
    * @brief Reads the cell charge as a percentage.
    *
    * This reads the charge percentage as two separate components in the ChargeState struct: a
    * whole number percentage from 0-100 and a fractional percentage that is in units of 1/256.
    *
    * @return The cell charge on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_charge() noexcept -> Expected<ChargeState>;

   /**
    * @brief Reads the cell charge as a percentage.
    *
    * This reads the two separate charge components from read_charge() and combines both into a
    * single floating point value.
    *
    * @return The cell charge on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_precise_charge() noexcept -> Expected<float>;

   /**
    * @brief Reads the STATUS register and decodes its alert flags.
    *
    * @return The alert flags on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_alerts() noexcept -> Expected<AlertFlags>;

   /**
    * @brief Clears all alert flags and the reset indicator in the STATUS register.
    *
    * Call this after processing alerts to de-assert the ALRT pin.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto clear_alerts() noexcept -> Expected<void>;

   /**
    * @brief Sends a quick-start command to the device.
    *
    * This forces the IC to restart the fuel-gauge algorithm from an open-circuit voltage
    * measurement. Causes a brief SOC discontinuity. Use only when the cell is relaxed.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto quick_start() noexcept -> Expected<void>;

   /**
    * @brief Sends a power-on-reset command. The device reloads all OTP registers.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto reset() noexcept -> Expected<void>;

   /**
    * @brief Writes voltage alert levels to the device.
    *
    * @param voltage_alerts A struct containing the min and max voltage levels.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto write_voltage_alerts(VoltageAlerts voltage_alerts) noexcept -> Expected<void>;

   /**
    * @brief Reads voltage alert levels from device.
    *
    * @return The voltage alert levels on success, otherwise an error indicating why the read
    * failed.
    */
   [[nodiscard]] auto read_voltage_alerts() noexcept -> Expected<VoltageAlerts>;

   /**
    * @brief Reads the charge rate from the CRATE register.
    *
    * The charge rate is in units of percent per hour.
    *
    * @return An expected containing the charge rate on success., otherwise an error indicating why
    * the read failed.
    */
   [[nodiscard]] auto read_charge_rate() noexcept -> Expected<float>;

   /**
    * @brief Reads the ID from the VRESET/ID register.
    *
    * From the datasheet:
    * ID is an 8-bit read-only value that is one-time programmable at the factory, which can be used
    * as an identifier to distinguish multiple cell types in production. Writes to these bits are
    * ignored.
    *
    * @return An expected containing the ID from VRESET/ID register on success, otherwise an error
    * indicating why the write failed.
    */
   [[nodiscard]] auto read_id() noexcept -> Expected<std::uint8_t>;

   /**
    * @brief Reads the contents of the VRESET/ID register parsed into a struct.
    *
    * @return An expected type containing a struct with the contents of the VRESET/ID register on
    * success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_vreset_id() noexcept -> Expected<VoltageResetID>;

   /**
    * @brief Writes the VRESET/ID register with the contents of a VoltageResetID struct.
    *
    * @param vreset A struct with the corresponding VRESET/ID register values.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto write_vreset_id(VoltageResetID const& vreset) noexcept -> Expected<void>;

   /**
    * @brief Writes the VRESET threshold value of the VRESET/ID register.
    *
    * From the datasheet:
    * Adjusts a fast analog comparator and a slower digital ADC threshold to detect battery removal
    * and reinsertion. For captive batteries, set to 2.5V. For removable batteries, set to at least
    * 300mV below the application’s empty voltage, according to the desired reset threshold for your
    * application. If the comparator is enabled, the IC resets 1ms after VCELL rises above the
    * threshold. Otherwise, the IC resets 250ms after the VCELL register rises above the threshold.
    *
    * The theshold needs to be in the range [2280, 3480] mV and will be clamped if outside of that
    * range.
    *
    * @param voltage_mv The VRESET voltage in mV.
    * @return An empty expected type on success, otherwise an error indicating why the write failed.
    */
   auto write_vreset_threshold(std::uint16_t voltage_mv) noexcept -> Expected<void>;

 private:
   /**
    * @brief Writes an array of bytes to the device.
    *
    * @param data An array of data to write to the device.
    * @param nostop If true, signals that no stop bit should be sent and the next transaction should
    * begin with a restart. If false, signals that a stop bit should be sent followed by a start.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto i2c_write_(std::span<const std::byte> data, bool nostop = false) noexcept -> Expected<void>;

   /**
    * @brief Reads a register value from the device.
    *
    * This should directly follow a call to i2c_write().
    * @return The register value on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto i2c_read_() noexcept -> Expected<byte_array<2>>;

   /**
    * @brief Reads a register value.
    *
    * @param reg The register to read from.
    * @return The register value on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_register_(std::byte reg) noexcept -> Expected<RegisterValue>;

   /**
    * @brief Writes a register value.
    *
    * @param reg The register to write to.
    * @param value The data to write to the register.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   [[nodiscard]] auto write_register_(std::byte reg, RegisterValue value) noexcept
      -> Expected<void>;

   // The i2c Controller.
   ptl::i2c::Controller i2c_controller_;
};

} // namespace ptl::devices::i2c
