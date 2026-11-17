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
#include "ptl/crc.hpp"
#include "ptl/endian.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>

namespace ptl::devices::i2c
{

/**
 * @brief Represents an SHT45 temperature and humidity sensor from Sensirion.
 *
 * @tparam I2c The I2C controller the sensor is connected to, such as ptl::I2cController<0>. It
 * must already be initialized.
 */
template <typename I2c>
class Sht45
{
   // Receive buffer size, 6 bytes.
   static constexpr auto message_size_bytes = std::size_t{6};

   // The longest to wait for one I2C transfer.
   static constexpr auto transfer_timeout = std::chrono::milliseconds{10};

   // Command codes from the datasheet.
   static constexpr auto cmd_soft_reset = std::byte{0x94};

 public:
   // The i2c address of the device.
   static constexpr auto address = std::uint8_t{0x44};

   /**
    * @brief Error codes.
    */
   enum class Error
   {
      crc_check_failed,  /**< The CRC check failed */
      i2c_message_failed /**< There was a problem with I2C communication */
   };

   /**
    * @brief The Measurement modes for the sensor.
    */
   enum class MeasurementMode : std::uint8_t
   {
      high_precision_noheat = 0xFD,             /**< Measurement time ~6.9-8.3 ms, no heater */
      medium_precision_noheat = 0xF6,           /**< Measurement time ~3.7-4.5 ms, no heater */
      low_precision_noheat = 0xE0,              /**< Measurement time ~1.3-1.6 ms, no heater */
      high_precision_heater_200mw_1s = 0x39,    /**< 200mW heater for 1s before Measurement */
      high_precision_heater_200mw_100ms = 0x32, /**< 200mW heater for 100ms before
                                                  Measurement */
      high_precision_heater_110mw_1s = 0x2F,    /**< 110mW heater for 1s before Measurement */
      high_precision_heater_110mw_100ms = 0x24, /**< 110mW heater for 100ms before
                                                  Measurement */
      high_precision_heater_20mw_1s = 0x1E,     /**< 20mW heater for 1s before Measurement */
      high_precision_heater_20mw_100ms = 0x15   /**< 20mW heater for 100ms before
                                                  Measurement */
   };

   /**
    * @brief Measurement from the sensor.
    */
   struct Measurement
   {
      float temperature{0.0f};
      float relative_humidity{0.0f};
   };

   /**
    * @brief Constructor.
    * @note The default Measurement mode is MeasurementMode::high_precision_noheat.
    */
   constexpr Sht45() noexcept = default;

   /**
    * @brief Constructor.
    * @param mode The sensor's Measurement mode.
    */
   explicit constexpr Sht45(MeasurementMode mode) noexcept : mode_{mode} {}

   /**
    * @brief Sets the Measurement mode for the SHT45 sensor.
    * @param mode The sensor's Measurement mode.
    * @note This does not read or write over i2c.
    */
   constexpr auto set_mode(MeasurementMode mode) noexcept -> void { mode_ = mode; }

   /**
    * @brief Gets the current Measurement mode for the SHT45 sensor.
    * @param mode The sensor's Measurement mode.
    * @note This does not read or write over i2c.
    */
   [[nodiscard]] constexpr auto get_mode() const noexcept -> MeasurementMode { return mode_; }

   /**
    * @brief Tells the to begin measuring the temperature.
    * @return True if the command succeeded, false otherwise.
    * @note This performs an i2c write operation.
    */
   auto measure() noexcept -> bool { return i2c_write(static_cast<std::byte>(mode_)); }

   /**
    * @brief Tells the sensor to perform a soft reset.
    * @return True if the command succeeded, false otherwise.
    * @note This performs an i2c write operation.
    */
   auto reset() noexcept -> bool { return i2c_write(cmd_soft_reset); }

   /**
    * @brief Sets the Measurement mode for the SHT45 sensor.
    *
    * @return An expected type that either contains a tuple of the temperature and relative
    * humidity values or an error code. The first element of the tuple is the temperature;
    * the second is the relative humidtiy.
    *
    * @note This performs an i2c read operation.
    */
   [[nodiscard]] auto read() noexcept -> std::expected<Measurement, Error>
   {
      auto buffer = std::array<std::byte, message_size_bytes>{};
      if (not i2c_read(buffer))
      {
         return std::unexpected{Error::i2c_message_failed};
      }
      return parse(buffer);
   }

 private:
   /**
    * @brief Calculates the temperature from the integral value sent from the sensor.
    * @return The temperature in degrees [C].
    */
   [[nodiscard]] static constexpr auto calc_temp(std::uint16_t value) noexcept -> float
   {
      // Magic equation from datasheet.
      return static_cast<float>(value) * 175.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
             45.0f;
   }

   /**
    * @brief Calculates the relative humidity from the integral value sent from the sensor.
    * @return The relative humidity as a percentage.
    */
   [[nodiscard]] static constexpr auto calc_rh(std::uint16_t value) noexcept -> float
   {
      // Magic equation from datasheet.
      return static_cast<float>(value) * 125.0f / (std::numeric_limits<std::uint16_t>::max() - 1) -
             6.0f;
   }

   /**
    * @brief Parses the byte buffer sent from the sensor.
    *
    * @return An expected type that either contains a tuple of the temperature and relative
    * humidity values or an error code. The first element of the tuple is the temperature;
    * the second is the relative humidtiy.
    */
   [[nodiscard]] static constexpr auto parse(std::span<const std::byte> buffer) noexcept
      -> std::expected<Measurement, Error>
   {
      // Temperature data in bytes.
      auto temp_data = buffer.subspan<0, 2>();
      auto temp_crc = buffer[2];
      // Relative humidity in bytes.
      auto rh_data = buffer.subspan<3, 2>();
      auto rh_crc = buffer[5];

      using Crc = Crc8<crc8::Nrsc5>;
      if (not(Crc::validate(temp_data, temp_crc) && Crc::validate(rh_data, rh_crc)))
      {
         return std::unexpected{Error::crc_check_failed};
      }

      return Measurement{
         .temperature = calc_temp(big_to_native(from_bytes<std::uint16_t>(temp_data))),
         .relative_humidity = calc_rh(big_to_native(from_bytes<std::uint16_t>(rh_data)))};
   }

   /**
    * @brief Sends a command byte to the sensor.
    * @return Whether the sensor acknowledged it.
    */
   auto i2c_write(std::byte command) noexcept -> bool
   {
      return I2c::write_for(address, std::array{command}, transfer_timeout).has_value();
   }

   /**
    * @brief Reads a measurement from the sensor.
    * @return Whether the whole measurement was read.
    */
   auto i2c_read(std::span<std::byte, message_size_bytes> buffer) noexcept -> bool
   {
      return I2c::read_for(address, buffer, transfer_timeout).has_value();
   }

 private:
   // Measurement mode.
   MeasurementMode mode_{MeasurementMode::high_precision_noheat};
};

} // namespace ptl::devices::i2c
