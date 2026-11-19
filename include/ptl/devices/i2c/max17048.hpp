/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/bit.hpp"
#include "ptl/endian.hpp"
#include "ptl/i2c/i2c.hpp"
#include "ptl/i2c/i2c_error.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace ptl::devices::i2c
{
/**
 * @brief A class for interfacing with a MAX17048 battery monitor IC over i2c.
 *
 * @tparam I2c The I2C controller the IC is connected to, such as ptl::I2c<0>. It must
 * already be initialized.
 */
template <typename I2c>
class Max17048
{
   /**
    * @brief Alias for the register type.
    */
   using RegisterValue = std::uint16_t;

   // The longest to wait for one I2C transfer.
   static constexpr auto transfer_timeout = std::chrono::milliseconds{10};

   // ---------------------------------------------------------------------------------------------|
   // Table 2. Register Summary                                                                    |
   // ---------------------------------------------------------------------------------------------|
   // | Addr    | Name      | LSB           | R/W | Default | Description                          |
   // |---------|-----------|---------------|-----|---------|--------------------------------------|
   // | 0x02    | VCELL     | 78.125uV/cell | R   | —       | ADC measurement of VCELL             |
   // | 0x04    | SOC       | 1%/256        | R   | —       | Battery state of charge              |
   // | 0x06    | MODE      | —             | R/W | 0x0000  | Quick-start, hibernate, sleep mode   |
   // | 0x08    | VERSION   | —             | R   | 0x001_  | IC production version                |
   // | 0x0A    | HIBRT     | —             | R/W | 0x8030  | Hibernate mode entry/exit thresholds |
   // | 0x0C    | CONFIG    | —             | R/W | 0x971C  | Sleep, alert indicators, compensation|
   // | 0x14    | VALRT     | —             | R/W | 0x00FF  | VCELL alert range thresholds         |
   // | 0x16    | CRATE     | 0.208%/hr     | R   | —       | Approx. charge/discharge rate        |
   // | 0x18    | VRESET/ID | —             | R/W | 0x96__  | VCELL reset threshold; chip ID       |
   // | 0x1A    | STATUS    | —             | R/W | 0x01__  | Alert status: VH, VL, VR, HD, SC, RI |
   // | 0x40–7F | TABLE     | —             | W   | —       | Battery model parameters             |
   // | 0xFE    | CMD       | —             | R/W | 0xFFFF  | Sends POR command                    |
   // ---------------------------------------------------------------------------------------------|

   // VCELL - ADC measurement of vell voltage.
   static constexpr auto vcell_register = std::byte{0x02};
   // SOC - Battery state of charge.
   static constexpr auto soc_register = std::byte{0x04};
   // MODE - Initiates quick-start, reports hibernate mode, and enables sleep mode.
   static constexpr auto mode_register = std::byte{0x06};
   // VERSION - IC production version.
   static constexpr auto version_register = std::byte{0x08};
   // HIBRT - Controls thresholds for entering and exiting hibernate mode.
   static constexpr auto hibernate_register = std::byte{0x0A};
   // CONFIG - Compensation to optimize performance, sleep mode, alert indicators, and configuration.
   static constexpr auto config_register = std::byte{0x0C};
   // VALRT - Configures the VCELL range outside of which alerts are generated.
   static constexpr auto voltage_alert_register = std::byte{0x14};
   // CRATE - Approximate charge or discharge rate of the battery.
   static constexpr auto charge_rate_register = std::byte{0x16};
   // VRESER/ID - Configures VCELL threshold below which the IC resets itself, ID is a one-time
   // factory-programmable identifier.
   static constexpr auto vreset_id_register = std::byte{0x18};
   // STATUS - Indicates overvoltage, undervoltage, SOC change, SOC low, and reset alerts.
   static constexpr auto status_register = std::byte{0x1A};
   // CMD - Sends POR command.
   static constexpr auto command_register = std::byte{0xFE};

   // --------------------------------------------------------------------------
   // MODE - Register bits
   // --------------------------------------------------------------------------

   // W - Enables sleep mode (the SLEEP bit in the CONFIG register engages sleep).
   static constexpr auto mode_enable_sleep = std::uint16_t{0x2000};
   // R - Indicates when the IC is in hibernate mode.
   static constexpr auto mode_hibernate_status = std::uint16_t{0x1000};
   // W - This also clears the EnSleep bit.
   static constexpr auto mode_quick_start = std::uint16_t{0x4000};

   // --------------------------------------------------------------------------
   // POR - Register bits
   // --------------------------------------------------------------------------

   // R/W - Causes the device to completely reset as if power were removed.
   static constexpr auto command_por = std::uint16_t{0x5400};

   // --------------------------------------------------------------------------
   // HIBRT - Register bits
   // --------------------------------------------------------------------------

   // Always use hibernate mode.
   static constexpr auto hibernate_enable = std::uint16_t{0xFFFF};
   // Disable hibernate mode.
   static constexpr auto hibernate_disable = std::uint16_t{0x0000};

   // --------------------------------------------------------------------------
   // CONFIG - Register bits
   // --------------------------------------------------------------------------

   // R/W - Upper byte: RCOMP, the temperature compensation value.
   static constexpr auto config_rcomp_mask = std::uint16_t{0xFF00};
   // R/W - Puts the IC in sleep mode when MODE.EnSleep is set.
   static constexpr auto config_sleep = std::uint16_t{0x0080};
   // R/W - ALSC: alerts when SOC changes by at least 1%.
   static constexpr auto config_alsc = std::uint16_t{0x0040};
   // R/W - ALRT: set by the IC when an alert occurs. The ALRT pin stays low until it is cleared.
   static constexpr auto config_alrt = std::uint16_t{0x0020};
   // R/W - ATHD: the low SOC alert fires at (32 - ATHD)%.
   static constexpr auto config_athd_mask = std::uint16_t{0x001F};

   // --------------------------------------------------------------------------
   // STATUS - Register bits
   // --------------------------------------------------------------------------

   // R/W - The alert flags RI, VH, VL, VR, HD and SC (bits 8-13).
   static constexpr auto status_alert_flags = std::uint16_t{0x3F00};
   // R/W - EnVR: enables the voltage reset alert (STATUS.VR).
   static constexpr auto status_enable_voltage_reset_alert = std::uint16_t{0x4000};

   // --------------------------------------------------------------------------
   // Unit conversions
   // --------------------------------------------------------------------------

   // VALRT.MIN and VALRT.MAX: 1 LSB = 20mV.
   static constexpr auto voltage_alert_mv_units = std::uint16_t{20};
   // CRATE and HIBRT.HibThr: 1 LSB = 0.208%/hr.
   static constexpr auto charge_rate_units = 0.208f;
   // HIBRT.ActThr: 1 LSB = 1.25mV, so mV = raw * 5 / 4.
   static constexpr auto active_threshold_max_mv = std::uint16_t{255 * 5 / 4};
   // The ATHD field sets the low SOC alert between 1% and 32%.
   static constexpr auto low_charge_min_percent = std::uint8_t{1};
   static constexpr auto low_charge_max_percent = std::uint8_t{32};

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
    * @brief Hibernate mode entry and exit thresholds (HIBRT register).
    *
    * The IC enters hibernate mode when the absolute charge rate stays below hibernate_rate for
    * 6 minutes, and leaves it when the cell voltage differs from its estimated open-circuit
    * voltage by more than active_voltage_mv at any ADC sample.
    *
    * The power-on default (HIBRT = 0x8030) is hibernate_rate = 26.624%/hr, active_voltage_mv =
    * 60mV.
    */
   struct HibernateThresholds
   {
      float hibernate_rate;            ///< %/hr. 1 LSB = 0.208%/hr, max 53.04%/hr.
      std::uint16_t active_voltage_mv; ///< mV. 1 LSB = 1.25mV, max 318mV.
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
   using Expected = I2cExpected<T>;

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
    * @brief Clears all alert flags and the reset indicator, and de-asserts the ALRT pin.
    *
    * Clears the flag bits in STATUS and the ALRT bit in CONFIG. The other bits in both registers,
    * such as STATUS.EnVR and the CONFIG settings, are kept. Call this after processing alerts.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto clear_alerts() noexcept -> Expected<void>;

   /**
    * @brief Enables or disables the voltage reset alert (STATUS.EnVR).
    *
    * When enabled, the IC raises an alert (STATUS.VR) when VCELL drops below the VRESET threshold.
    * Off at power-on.
    *
    * @param enable True to enable the alert.
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto set_voltage_reset_alert(bool enable) noexcept -> Expected<void>;

   /**
    * @brief Enables or disables the alert on every 1% change in state of charge (CONFIG.ALSC).
    *
    * Off at power-on.
    *
    * @param enable True to enable the alert.
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto set_charge_change_alert(bool enable) noexcept -> Expected<void>;

   /**
    * @brief Reads the state of charge at which the low charge alert fires (CONFIG.ATHD).
    *
    * @return The threshold in percent (1-32) on success, otherwise an error indicating why the
    * read failed.
    */
   [[nodiscard]] auto read_low_charge_threshold() noexcept -> Expected<std::uint8_t>;

   /**
    * @brief Writes the state of charge at which the low charge alert fires (CONFIG.ATHD).
    *
    * The threshold must be in the range [1, 32] percent and will be clamped if outside of that
    * range. The power-on default is 4%.
    *
    * @param percent The threshold in percent.
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto write_low_charge_threshold(std::uint8_t percent) noexcept -> Expected<void>;

   /**
    * @brief Reads the temperature compensation value (CONFIG.RCOMP).
    *
    * @return The RCOMP value on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_rcomp() noexcept -> Expected<std::uint8_t>;

   /**
    * @brief Writes the temperature compensation value (CONFIG.RCOMP).
    *
    * For best accuracy the host should update RCOMP as the battery temperature changes. With the
    * default battery model (RCOMP0 = 0x97, TempCoUp = -0.5, TempCoDown = -5.0):
    *
    *    RCOMP = RCOMP0 + (T - 20) * TempCoUp     for T > 20°C
    *    RCOMP = RCOMP0 + (T - 20) * TempCoDown   otherwise
    *
    * A custom battery model provides its own values.
    *
    * @param rcomp The RCOMP value.
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto write_rcomp(std::uint8_t rcomp) noexcept -> Expected<void>;

   /**
    * @brief Puts the IC in sleep mode.
    *
    * Sets MODE.EnSleep and CONFIG.SLEEP. In sleep mode the IC halts all operations, so the
    * measurements and alerts stop updating until wake() is called.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto sleep() noexcept -> Expected<void>;

   /**
    * @brief Takes the IC out of sleep mode by clearing CONFIG.SLEEP.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   auto wake() noexcept -> Expected<void>;

   /**
    * @brief Checks whether the IC is in hibernate mode (MODE.HibStat).
    *
    * @return True if the IC is hibernating on success, otherwise an error indicating why the read
    * failed.
    */
   [[nodiscard]] auto is_hibernating() noexcept -> Expected<bool>;

   /**
    * @brief Reads the hibernate mode entry and exit thresholds.
    *
    * @return The thresholds on success, otherwise an error indicating why the read failed.
    */
   [[nodiscard]] auto read_hibernate_thresholds() noexcept -> Expected<HibernateThresholds>;

   /**
    * @brief Writes the hibernate mode entry and exit thresholds.
    *
    * Values above the maximums in HibernateThresholds are clamped.
    *
    * @param thresholds The thresholds.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto write_hibernate_thresholds(HibernateThresholds thresholds) noexcept -> Expected<void>;

   /**
    * @brief Keeps the IC in hibernate mode all the time.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto always_hibernate() noexcept -> Expected<void>;

   /**
    * @brief Stops the IC from entering hibernate mode.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto disable_hibernate() noexcept -> Expected<void>;

   /**
    * @brief Sends a quick-start command to the device.
    *
    * This forces the IC to restart the fuel-gauge algorithm from an open-circuit voltage
    * measurement. Causes a brief SOC discontinuity. Use only when the cell is relaxed.
    *
    * This also clears MODE.EnSleep, so call sleep() again afterwards if needed.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto quick_start() noexcept -> Expected<void>;

   /**
    * @brief Sends a power-on-reset command. The device reloads all OTP registers.
    *
    * The IC resets as the last bit is clocked in, so it does not acknowledge the final byte. That
    * NACK is treated as success.
    *
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto reset() noexcept -> Expected<void>;

   /**
    * @brief Writes voltage alert levels to the device.
    *
    * Levels must be in the range [0, 5100] mV and will be clamped if outside of that range.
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
    * The charge rate is in units of percent per hour. Positive while charging, negative while
    * discharging.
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

   /**
    * @brief Changes some bits of a register and keeps the rest.
    *
    * Reads the register, clears the bits in clear_mask, sets the bits in set_mask, and writes the
    * result back.
    *
    * @param reg The register to modify.
    * @param clear_mask The bits to clear.
    * @param set_mask The bits to set.
    * @return An empty std::expected on success, otherwise an error indicating why the transfer
    * failed.
    */
   [[nodiscard]] auto modify_register_(
      std::byte reg, RegisterValue clear_mask, RegisterValue set_mask) noexcept -> Expected<void>;
};

// --------------------------------------------------------------------------
// Max17048::AlertFlags
// --------------------------------------------------------------------------

template <typename I2c>
auto Max17048<I2c>::AlertFlags::from_int(RegisterValue raw) noexcept -> AlertFlags
{
   return {
      .reset_indicator = static_cast<bool>(bits_at(raw, 8)),
      .voltage_high = static_cast<bool>(bits_at(raw, 9)),
      .voltage_low = static_cast<bool>(bits_at(raw, 10)),
      .voltage_reset = static_cast<bool>(bits_at(raw, 11)),
      .soc_low = static_cast<bool>(bits_at(raw, 12)),
      .soc_change = static_cast<bool>(bits_at(raw, 13))};
}

// --------------------------------------------------------------------------
// Max17048::VoltageResetID
// --------------------------------------------------------------------------

template <typename I2c>
auto Max17048<I2c>::VoltageResetID::clamp_voltage(std::uint16_t input_voltage_mv) noexcept
   -> std::uint16_t
{
   return std::clamp(input_voltage_mv, min_voltage_mv, max_voltage_mv);
}

template <typename I2c>
auto Max17048<I2c>::VoltageResetID::from_int(RegisterValue raw) noexcept -> VoltageResetID
{
   auto bytes = to_bytes(raw);
   // Unique identifier of the IC is the lowest byte.
   auto real_id = static_cast<std::uint8_t>(bytes[0]);
   // Convert upper 7 bits of the upper byte to a real voltage value.
   auto vreset = std::to_underlying(bytes[1]);
   auto real_voltage = static_cast<std::uint16_t>(mv_units * shr(vreset, 1));
   // Get the analog comparator disabled value from the lowest bit of the upper byte.
   auto analog_comp = static_cast<bool>(bits_at(vreset, 0));

   // Return the VoltageResetID struct.
   return {.voltage_level = real_voltage, .id = real_id, .disable_analog_comparator = analog_comp};
}

template <typename I2c>
auto Max17048<I2c>::VoltageResetID::to_int(VoltageResetID const& vreset) noexcept -> RegisterValue
{
   // Convert the voltage level back to it's raw integral form for the IC.
   auto raw_voltage = clamp_voltage(vreset.voltage_level) / mv_units;
   // Convert to a byte and set the upper 7 bits to the raw integral voltage value. The lowest
   // bit is the analog comparator disable bit. Also set that bit if the bool value for that is
   // true.
   auto voltage_byte =
      static_cast<std::byte>(set_bits_if(shl(raw_voltage, 1), vreset.disable_analog_comparator, 0));
   // The lowest byte is a unique identifer for the IC.
   auto id_byte = static_cast<std::byte>(vreset.id);
   // Create the RegisterValue (std::uint16_t) from the byte array.
   return from_bytes<RegisterValue>(ByteArray<2>{id_byte, voltage_byte});
}

// --------------------------------------------------------------------------
// Max17048
// --------------------------------------------------------------------------

template <typename I2c>
auto Max17048<I2c>::read_version() noexcept -> Expected<RegisterValue>
{
   return read_register_(version_register);
}

template <typename I2c>
auto Max17048<I2c>::read_voltage() noexcept -> Expected<std::uint32_t>
{
   // Cell voltage in millivolts (e.g. 3700 = 3.700 V).
   // Resolution: 1.25 mV (= 16 × 78.125 µV per datasheet LSB).
   // 1 LSB = 78.125µV, full 16-bit value
   // voltage_mV = raw * 78125 / 1000000
   //            = raw * 5 / 64
   return read_register_(vcell_register)
      .transform([](RegisterValue raw) { return (static_cast<std::uint32_t>(raw) * 5u) / 64u; });
}

template <typename I2c>
auto Max17048<I2c>::read_charge() noexcept -> Expected<ChargeState>
{
   // State of charge as a raw 16-bit value.
   //   Bits [15:8] — integer percent (0–100)
   //   Bits  [7:0] — fractional 1/256 percent
   return read_register_(soc_register)
      .transform(
         [](RegisterValue raw) -> ChargeState
         {
            auto bytes = to_bytes(raw);
            return {to_underlying(bytes[1]), to_underlying(bytes[0])};
         });
}

template <typename I2c>
auto Max17048<I2c>::read_precise_charge() noexcept -> Expected<float>
{
   return read_charge().transform(
      [](auto const& charge)
      {
         return static_cast<float>(charge.integer_percent) +
                static_cast<float>(charge.fractional_percent) / 256.0f;
      });
}

template <typename I2c>
auto Max17048<I2c>::read_alerts() noexcept -> Expected<AlertFlags>
{
   return read_register_(status_register).transform(&AlertFlags::from_int);
}

template <typename I2c>
auto Max17048<I2c>::clear_alerts() noexcept -> Expected<void>
{
   // Writing the whole STATUS register would also clear EnVR, so only clear the flag bits. The
   // ALRT pin stays asserted until CONFIG.ALRT is cleared as well.
   return modify_register_(status_register, status_alert_flags, 0).and_then(
      [this] { return modify_register_(config_register, config_alrt, 0); });
}

template <typename I2c>
auto Max17048<I2c>::set_voltage_reset_alert(bool enable) noexcept -> Expected<void>
{
   // Leave the flag bits alone: modify_register_ writes them back with the values it just read,
   // so only EnVR changes.
   return enable ? modify_register_(status_register, 0, status_enable_voltage_reset_alert)
                 : modify_register_(status_register, status_enable_voltage_reset_alert, 0);
}

template <typename I2c>
auto Max17048<I2c>::set_charge_change_alert(bool enable) noexcept -> Expected<void>
{
   return enable ? modify_register_(config_register, 0, config_alsc)
                 : modify_register_(config_register, config_alsc, 0);
}

template <typename I2c>
auto Max17048<I2c>::read_low_charge_threshold() noexcept -> Expected<std::uint8_t>
{
   return read_register_(config_register)
      .transform(
         [](RegisterValue raw)
         { return static_cast<std::uint8_t>(low_charge_max_percent - (raw & config_athd_mask)); });
}

template <typename I2c>
auto Max17048<I2c>::write_low_charge_threshold(std::uint8_t percent) noexcept -> Expected<void>
{
   const auto clamped = std::clamp(percent, low_charge_min_percent, low_charge_max_percent);
   const auto athd = static_cast<RegisterValue>(low_charge_max_percent - clamped);
   return modify_register_(config_register, config_athd_mask, athd);
}

template <typename I2c>
auto Max17048<I2c>::read_rcomp() noexcept -> Expected<std::uint8_t>
{
   return read_register_(config_register)
      .transform([](RegisterValue raw) { return static_cast<std::uint8_t>(shr(raw, 8)); });
}

template <typename I2c>
auto Max17048<I2c>::write_rcomp(std::uint8_t rcomp) noexcept -> Expected<void>
{
   return modify_register_(
      config_register, config_rcomp_mask, shl(static_cast<RegisterValue>(rcomp), 8));
}

template <typename I2c>
auto Max17048<I2c>::sleep() noexcept -> Expected<void>
{
   // QuickStart and EnSleep are the only writable MODE bits, so writing the whole register is safe.
   return write_register_(mode_register, mode_enable_sleep)
      .and_then([this] { return modify_register_(config_register, 0, config_sleep); });
}

template <typename I2c>
auto Max17048<I2c>::wake() noexcept -> Expected<void>
{
   return modify_register_(config_register, config_sleep, 0);
}

template <typename I2c>
auto Max17048<I2c>::is_hibernating() noexcept -> Expected<bool>
{
   return read_register_(mode_register)
      .transform([](RegisterValue raw) { return (raw & mode_hibernate_status) != 0; });
}

template <typename I2c>
auto Max17048<I2c>::read_hibernate_thresholds() noexcept -> Expected<HibernateThresholds>
{
   return read_register_(hibernate_register)
      .transform(
         [](RegisterValue raw) -> HibernateThresholds
         {
            auto bytes = to_bytes(raw);
            auto rate = static_cast<float>(std::to_underlying(bytes[1])) * charge_rate_units;
            auto active_mv = static_cast<std::uint16_t>(std::to_underlying(bytes[0]) * 5u / 4u);
            return {.hibernate_rate = rate, .active_voltage_mv = active_mv};
         });
}

template <typename I2c>
auto Max17048<I2c>::write_hibernate_thresholds(HibernateThresholds thresholds) noexcept
   -> Expected<void>
{
   // Round the rate to the nearest LSB, then clamp both fields to one byte.
   const auto rate_lsb =
      std::clamp(thresholds.hibernate_rate / charge_rate_units + 0.5f, 0.0f, 255.0f);
   const auto active_mv = std::min(thresholds.active_voltage_mv, active_threshold_max_mv);
   auto bytes = ByteArray<2>{
      static_cast<std::byte>(active_mv * 4u / 5u), static_cast<std::byte>(rate_lsb)};
   return write_register_(hibernate_register, from_bytes<RegisterValue>(bytes));
}

template <typename I2c>
auto Max17048<I2c>::always_hibernate() noexcept -> Expected<void>
{
   return write_register_(hibernate_register, hibernate_enable);
}

template <typename I2c>
auto Max17048<I2c>::disable_hibernate() noexcept -> Expected<void>
{
   return write_register_(hibernate_register, hibernate_disable);
}

template <typename I2c>
auto Max17048<I2c>::quick_start() noexcept -> Expected<void>
{
   return write_register_(mode_register, mode_quick_start);
}

template <typename I2c>
auto Max17048<I2c>::reset() noexcept -> Expected<void>
{
   // The IC resets as the last bit is clocked in and never acknowledges the final byte, so a data
   // NACK after the register byte and first data byte were acknowledged means the command landed.
   return write_register_(command_register, command_por)
      .or_else(
         [](I2cError error) -> Expected<void>
         {
            if (error.code == I2cErrorCode::data_nack and error.bytes_transferred == 2)
            {
               return {};
            }
            return std::unexpected(error);
         });
}

template <typename I2c>
auto Max17048<I2c>::write_voltage_alerts(VoltageAlerts voltage_alerts) noexcept -> Expected<void>
{
   // Each level is one byte, so anything above 255 * 20mV would wrap without the clamp.
   static constexpr auto max_mv = static_cast<std::uint16_t>(255 * voltage_alert_mv_units);
   auto to_byte = [](std::uint16_t mv)
   { return static_cast<std::byte>(std::min(mv, max_mv) / voltage_alert_mv_units); };
   // MIN is the upper byte and MAX the lower byte.
   auto bytes = ByteArray<2>{to_byte(voltage_alerts.max), to_byte(voltage_alerts.min)};
   return write_register_(voltage_alert_register, from_bytes<RegisterValue>(bytes));
}

template <typename I2c>
auto Max17048<I2c>::read_voltage_alerts() noexcept -> Expected<VoltageAlerts>
{
   return read_register_(voltage_alert_register)
      .transform(
         [](auto raw) -> VoltageAlerts
         {
            auto bytes = to_bytes(raw);
            auto min =
               static_cast<std::uint16_t>(std::to_underlying(bytes[1]) * voltage_alert_mv_units);
            auto max =
               static_cast<std::uint16_t>(std::to_underlying(bytes[0]) * voltage_alert_mv_units);
            return {.min = min, .max = max};
         });
}

template <typename I2c>
auto Max17048<I2c>::read_charge_rate() noexcept -> Expected<float>
{
   return read_register_(charge_rate_register)
      .transform(
         [](RegisterValue raw) -> float
         {
            // CRATE is two's complement: negative while discharging.
            return static_cast<float>(std::bit_cast<std::int16_t>(raw)) * charge_rate_units;
         });
}

template <typename I2c>
auto Max17048<I2c>::read_id() noexcept -> Expected<std::uint8_t>
{
   return read_register_(vreset_id_register)
      .transform(
         [](auto raw) -> std::uint8_t
         {
            auto bytes = to_bytes(raw);
            return static_cast<std::uint8_t>(bytes[0]);
         });
}

template <typename I2c>
auto Max17048<I2c>::read_vreset_id() noexcept -> Expected<VoltageResetID>
{
   return read_register_(vreset_id_register).transform(&Max17048::VoltageResetID::from_int);
}

template <typename I2c>
auto Max17048<I2c>::write_vreset_id(VoltageResetID const& vreset) noexcept -> Expected<void>
{
   return write_register_(vreset_id_register, Max17048::VoltageResetID::to_int(vreset));
}

template <typename I2c>
auto Max17048<I2c>::write_vreset_threshold(std::uint16_t voltage_mv) noexcept -> Expected<void>
{
   return read_vreset_id().and_then(
      [&](VoltageResetID&& vreset) -> Expected<void>
      {
         vreset.voltage_level = voltage_mv;
         return write_vreset_id(vreset);
      });
}

// --------------------------------------------------------------------------
// Max17048 (private)
// --------------------------------------------------------------------------

template <typename I2c>
auto Max17048<I2c>::read_register_(std::byte reg) noexcept -> Expected<RegisterValue>
{
   // Select the register and keep the bus, then read it back after a repeated START.
   return I2c::write_for(address, std::array{reg}, transfer_timeout, I2cBegin::start, I2cEnd::hold)
      .and_then(
         [] { return I2c::template read_for<2>(address, transfer_timeout, I2cBegin::restart); })
      .transform([](auto raw) { return big_to_native(from_bytes<RegisterValue>(raw)); });
}

template <typename I2c>
auto Max17048<I2c>::write_register_(std::byte reg, RegisterValue value) noexcept -> Expected<void>
{
   auto tx_buffer = ByteArray<3>{reg};
   to_bytes(native_to_big(value), std::span{tx_buffer}.last<2>());
   return I2c::write_for(address, tx_buffer, transfer_timeout);
}

template <typename I2c>
auto Max17048<I2c>::modify_register_(
   std::byte reg, RegisterValue clear_mask, RegisterValue set_mask) noexcept -> Expected<void>
{
   return read_register_(reg).and_then(
      [=, this](RegisterValue value)
      {
         const auto updated = static_cast<RegisterValue>((value & ~clear_mask) | set_mask);
         return write_register_(reg, updated);
      });
}

} // namespace ptl::devices::i2c
