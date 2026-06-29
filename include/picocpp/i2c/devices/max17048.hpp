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
#include <expected>
#include <span>

namespace picocpp::i2c
{

/**
 * @brief
 * @param bit_position
 * @return
 */
[[nodiscard]] constexpr auto bit_value(int index) noexcept -> std::uint32_t { return 1u << index; }

class max17048
{
   using register_value_type = std::uint16_t;

   using receive_buffer_type = std::array<std::byte, 2>;
   using transmit_buffer_type = std::array<std::byte, 3>;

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

   /**
    * @brief
    */
   enum class i2c_error
   {
      device_not_found,
      timed_out,
      incomplete_transfer,
      unknown
   };

   template <typename T>
   using expected_type = std::expected<T, i2c_error>;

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
    * @param sdk_error
    * @return
    */
   [[nodiscard]]
   static constexpr auto convert_sdk_error(pico_error_codes sdk_error) noexcept -> i2c_error;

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

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//

namespace dd
{

// ── Error ─────────────────────────────────────────────────────────────────────

enum class Max17048Error : uint8_t
{
   WriteFailure,
   ReadFailure,
};

template <typename T>
using Result = std::expected<T, Max17048Error>;

// ── Alert flags decoded from the STATUS register ──────────────────────────────

struct AlertFlags
{
   bool reset_indicator : 1; // RI  — device experienced a power-on reset
   bool voltage_high : 1;    // VH  — VCELL exceeded VALRT.MAX
   bool voltage_low : 1;     // VL  — VCELL fell below VALRT.MIN
   bool voltage_reset : 1;   // VR  — VCELL fell below VRESET threshold
   bool soc_low : 1;         // HD  — SOC fell below alert threshold (ATHD)
   bool soc_change : 1;      // SC  — SOC changed by ≥1% (when ALSC is set)
};

// ── Configuration written to the CONFIG register ──────────────────────────────

struct Max17048Config
{
   // Temperature compensation byte. 0x97 is the datasheet default for room temp.
   // Adjust per the MAX17048 RCOMP characterisation procedure if needed.
   uint8_t rcomp = 0x97;

   // Enter sleep mode (very low quiescent current; I2C still responds).
   bool sleep = false;

   // Generate an alert (ALRT pin + STATUS.SC) on every 1% SOC change.
   bool alert_on_soc_change = false;

   // SOC low-alert threshold in whole percent [1, 32].
   // An alert fires when SOC drops below this value.
   uint8_t alert_threshold_pct = 4;
};

// ── Voltage-alert thresholds written to the VALRT register ───────────────────

struct VoltageAlerts
{
   // High-voltage alert threshold in mV (1 LSB = 20 mV, range 0–5100 mV).
   uint16_t max_mv = 4200;
   // Low-voltage alert threshold in mV (1 LSB = 20 mV, range 0–5100 mV).
   uint16_t min_mv = 3000;
};

// ── Driver ────────────────────────────────────────────────────────────────────

class Max17048
{
 public:
   static constexpr uint8_t kDefaultAddress = 0x36;

   explicit Max17048(i2c_inst_t* i2c, uint8_t address = kDefaultAddress) noexcept
       : i2c_{i2c}, address_{address}
   {
   }

   // Not copyable — owns an I2C bus reference.
   Max17048(const Max17048&) = delete;
   Max17048& operator=(const Max17048&) = delete;
   Max17048(Max17048&&) = default;
   Max17048& operator=(Max17048&&) = default;

   // ── Identity ─────────────────────────────────────────────────────────────

   // Returns the IC production version word (typically 0x0011 or 0x0012).
   // Useful to confirm the device is present and responding.
   [[nodiscard]] Result<uint16_t> version() const { return read_reg(Reg::VERSION); }

   // ── Measurements ─────────────────────────────────────────────────────────

   // Cell voltage in millivolts (e.g. 3700 = 3.700 V).
   // Resolution: 1.25 mV (= 16 × 78.125 µV per datasheet LSB).
   [[nodiscard]] Result<uint32_t> voltage_mv() const
   {
      return read_reg(Reg::VCELL)
         .transform(
            [](uint16_t raw) -> uint32_t
            {
               // 1 LSB = 78.125µV, full 16-bit value
               // voltage_mV = raw * 78125 / 1000000
               //            = raw * 5 / 64
               return (static_cast<uint32_t>(raw) * 5u) / 64u;
               // Bits [15:4] hold the 12-bit ADC value; bits [3:0] are always 0.
               // voltage_µV = raw × 78.125 µV
               // voltage_mV = (raw >> 4) × (16 × 78.125) µV / 1000
               //            = (raw >> 4) × 1250 µV / 1000
               //            = (raw >> 4) × 5 / 4   [mV, integer arithmetic]
               return (static_cast<uint32_t>(raw >> 4) * 5u) / 4u;
            });
   }

   // State of charge as a raw 16-bit value.
   //   Bits [15:8] — integer percent (0–100)
   //   Bits  [7:0] — fractional 1/256 percent
   // Use soc_percent() for a simple whole-number result.
   [[nodiscard]] Result<uint16_t> soc_raw() const { return read_reg(Reg::SOC); }

   // State of charge, integer percent in [0, 100].
   [[nodiscard]] Result<uint8_t> soc_percent() const
   {
      return soc_raw().transform(
         [](uint16_t raw) -> uint8_t { return static_cast<uint8_t>(raw >> 8); });
   }

   // Charge / discharge rate as a signed raw value.
   // 1 LSB = 0.208 %/hr; positive = charging, negative = discharging.
   // Multiply by 208 and divide by 1000 for %/hr in fixed-point arithmetic.
   [[nodiscard]] Result<int16_t> charge_rate_raw() const
   {
      return read_reg(Reg::CRATE)
         .transform([](uint16_t raw) -> int16_t { return static_cast<int16_t>(raw); });
   }

   // ── Alerts ───────────────────────────────────────────────────────────────

   // Reads the STATUS register and decodes its alert flags.
   [[nodiscard]] Result<AlertFlags> alerts() const
   {
      return read_reg(Reg::STATUS)
         .transform(
            [](uint16_t raw) -> AlertFlags
            {
               return AlertFlags{
                  .reset_indicator = static_cast<bool>(raw & (1u << 15)),
                  .voltage_high = static_cast<bool>(raw & (1u << 10)),
                  .voltage_low = static_cast<bool>(raw & (1u << 9)),
                  .voltage_reset = static_cast<bool>(raw & (1u << 8)),
                  .soc_low = static_cast<bool>(raw & (1u << 7)),
                  .soc_change = static_cast<bool>(raw & (1u << 6)),
               };
            });
   }

   // Clears all alert flags and the reset indicator in the STATUS register.
   // Call this after processing alerts to de-assert the ALRT pin.
   [[nodiscard]] Result<void> clear_alerts() const { return write_reg(Reg::STATUS, 0x0000); }

   // ── Configuration ────────────────────────────────────────────────────────

   // Applies a Max17048Config to the CONFIG register.
   [[nodiscard]] Result<void> configure(const Max17048Config& cfg) const
   {
      // ATHD is stored as the two's-complement of the threshold:
      //   register_value = 32 − threshold_pct  (clamped to 5 bits)
      const uint8_t athd = static_cast<uint8_t>(32u - cfg.alert_threshold_pct) & 0x1Fu;
      const uint16_t config_word = (static_cast<uint16_t>(cfg.rcomp) << 8) |
                                   (cfg.sleep ? (1u << 7) : 0u) |
                                   (cfg.alert_on_soc_change ? (1u << 6) : 0u) | athd;
      return write_reg(Reg::CONFIG, config_word);
   }

   // Sets voltage alert thresholds in the VALRT register.
   [[nodiscard]] Result<void> set_voltage_alerts(const VoltageAlerts& va) const
   {
      // 1 LSB = 20 mV for both bytes; clamp to uint8_t range.
      const uint8_t max_raw = static_cast<uint8_t>((va.max_mv / 20u) & 0xFFu);
      const uint8_t min_raw = static_cast<uint8_t>((va.min_mv / 20u) & 0xFFu);
      return write_reg(Reg::VALRT, (static_cast<uint16_t>(max_raw) << 8) | min_raw);
   }

   // ── Commands ─────────────────────────────────────────────────────────────

   // Sends a quick-start command, forcing the IC to restart the
   // fuel-gauge algorithm from an open-circuit voltage measurement.
   // Causes a brief SOC discontinuity; use only when the cell is relaxed.
   [[nodiscard]] Result<void> quick_start() const { return write_reg(Reg::MODE, 0x4000); }

   // Sends a power-on-reset command.  The device reloads all OTP registers.
   [[nodiscard]] Result<void> reset() const { return write_reg(Reg::CMD, 0x5400); }

 private:
   // Register map (all 16-bit, big-endian on the wire).
   enum class Reg : uint8_t
   {
      VCELL = 0x02,
      SOC = 0x04,
      MODE = 0x06,
      VERSION = 0x08,
      HIBRT = 0x0A,
      CONFIG = 0x0C,
      VALRT = 0x14,
      CRATE = 0x16,
      VRESET = 0x18,
      STATUS = 0x1A,
      CMD = 0xFE,
   };

   // ── Low-level I2C primitives using std::span<std::byte> ──────────────────

   [[nodiscard]] Result<void> i2c_write(std::span<const std::byte> data, bool nostop) const
   {
      const int rc = i2c_write_blocking(
         i2c_, address_, reinterpret_cast<const uint8_t*>(data.data()), data.size(), nostop);
      if (rc < 0)
         return std::unexpected(Max17048Error::WriteFailure);
      return {};
   }

   [[nodiscard]] Result<void> i2c_read(std::span<std::byte> data, bool nostop) const
   {
      const int rc = i2c_read_blocking(
         i2c_, address_, reinterpret_cast<uint8_t*>(data.data()), data.size(), nostop);
      if (rc < 0)
         return std::unexpected(Max17048Error::ReadFailure);
      return {};
   }

   // ── Register helpers ─────────────────────────────────────────────────────

   // Writes a register address then reads back 2 bytes (big-endian).
   // Uses std::expected monadic chaining — no manual error propagation.
   [[nodiscard]] Result<uint16_t> read_reg(Reg reg) const
   {
      const std::array<std::byte, 1> tx{static_cast<std::byte>(reg)};
      std::array<std::byte, 2> rx{};

      return i2c_write(tx, /*nostop=*/true)
         .and_then([&]() -> Result<void> { return i2c_read(rx, /*nostop=*/false); })
         .transform(
            [&]() -> uint16_t
            {
               // MAX17048 sends MSB first.
               return (static_cast<uint16_t>(std::to_integer<uint8_t>(rx[0])) << 8) |
                      static_cast<uint16_t>(std::to_integer<uint8_t>(rx[1]));
            });
   }

   // Writes a register address followed by 2 data bytes (big-endian).
   [[nodiscard]] Result<void> write_reg(Reg reg, uint16_t value) const
   {
      const std::array<std::byte, 3> tx{
         static_cast<std::byte>(reg),
         static_cast<std::byte>((value >> 8) & 0xFFu),
         static_cast<std::byte>(value & 0xFFu),
      };
      return i2c_write(tx, /*nostop=*/false);
   }

   i2c_inst_t* i2c_;
   uint8_t address_;
};

} // namespace dd
