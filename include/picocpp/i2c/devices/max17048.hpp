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

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace picocpp::i2c
{

class max17048
{
   using register_value_type = std::uint16_t;

 public:
   // ── Table 1. Alert Interrupt Summary ─────────────────────────────────────────
   //
   // | Alert Function  | Where Configured  | Indicator Bit |
   // |-----------------|-------------------|---------------|
   // | Low SOC         | CONFIG.ATHD       | STATUS.HD     |
   // | SOC 1% change   | CONFIG.ALSC       | STATUS.SC     |
   // | Reset           | VRESET, STATUS.RI | STATUS.VR     |
   // | Overvoltage     | VALRT.MAX         | STATUS.VH     |
   // | Undervoltage    | VALRT.MIN         | STATUS.VL     |
   //
   struct alert_flags
   {
      bool reset_indicator; // RI  — device experienced a power-on reset
      bool voltage_high;    // VH  — VCELL exceeded VALRT.MAX
      bool voltage_low;     // VL  — VCELL fell below VALRT.MIN
      bool voltage_reset;   // VR  — VCELL fell below VRESET threshold
      bool soc_low;         // HD  — SOC fell below alert threshold (ATHD)
      bool soc_change;      // SC  — SOC changed by ≥1% (when ALSC is set)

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

   template <typename T>
   using expected_type = controller::expected_type<T>;

   /**
    * @brief Constructor,
    * @param i2c The I2C device to communicate over.
    * @note The default measurement mode is mode::HIGH_PRECISION_NOHEAT.
    */
   explicit max17048(controller i2c) : i2c_controller_{std::move(i2c)} {}

   // Returns the IC production version word (typically 0x0011 or 0x0012).
   // Useful to confirm the device is present and responding.
   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_version() noexcept -> expected_type<register_value_type>;

   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_voltage() noexcept -> expected_type<std::uint32_t>;

   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_raw_charge() noexcept
      -> expected_type<std::tuple<std::uint8_t, std::uint8_t>>;

   // State of charge, integer percent in [0, 100].
   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_charge() noexcept -> expected_type<std::uint8_t>;

   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_precise_charge() noexcept -> expected_type<float>;

   // Reads the STATUS register and decodes its alert flags.
   /**
    * @brief
    * @return
    */
   [[nodiscard]] auto read_alerts() noexcept -> expected_type<alert_flags>;

   // Clears all alert flags and the reset indicator in the STATUS register.
   // Call this after processing alerts to de-assert the ALRT pin.
   auto clear_alerts() noexcept -> expected_type<void>;

   // Sends a quick-start command, forcing the IC to restart the
   // fuel-gauge algorithm from an open-circuit voltage measurement.
   // Causes a brief SOC discontinuity; use only when the cell is relaxed.
   auto quick_start() noexcept -> expected_type<void>;

   // Sends a power-on-reset command.  The device reloads all OTP registers.
   auto reset() noexcept -> expected_type<void>;

 private:
   /**
    * @brief Converts a byte array to a uint16_t integer.
    * @return The 16-bit integral value of a 2-byte array.
    */
   [[nodiscard]]
   static constexpr auto to_uint16(std::span<const std::byte> buffer) noexcept
      -> register_value_type;

   /**
    * @brief
    *
    * @param data
    * @param nostop
    *
    * @return
    */
   auto i2c_write(std::span<const std::byte> data, bool nostop = false) noexcept
      -> expected_type<void>;

   /**
    * @brief
    *
    * @return
    */
   auto i2c_read() noexcept -> expected_type<register_value_type>;

   /**
    * @brief
    *
    * @param reg
    *
    * @return
    */
   auto read_register(std::byte reg) noexcept -> expected_type<register_value_type>;

   // Writes a register address followed by 2 data bytes (big-endian).
   /**
    * @brief
    *
    * @param reg
    * @param value
    *
    * @return
    */
   [[nodiscard]] auto write_register(std::byte reg, register_value_type value) noexcept
      -> expected_type<void>;

   // The i2c instance.
   controller i2c_controller_;
};

} // namespace picocpp::i2c
