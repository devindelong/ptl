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

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

namespace ptl::devices::i2c
{

/**
 * @brief Represents an SHT45 temperature and humidity sensor from Sensirion.
 */
class Sht45
{
   // Receive buffer size, 6 bytes.
   static constexpr auto message_size_bytes = 6;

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
    * @brief Constructor,
    * @param i2c The I2C device to communicate over.
    * @note The default Measurement mode is mode::HIGH_PRECISION_NOHEAT.
    */
   explicit Sht45(ptl::i2c::Controller i2c)
       : i2c_controller_{std::move(i2c)}, mode_{MeasurementMode::high_precision_noheat}
   {
   }

   /**
    * @brief Constructor,
    * @param i2c The I2C device to communicate over.
    * @param mode The sensor's Measurement mode.
    */
   explicit Sht45(ptl::i2c::Controller i2c, MeasurementMode mode)
       : i2c_controller_{std::move(i2c)}, mode_{mode}
   {
   }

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
   auto measure() noexcept -> bool;

   /**
    * @brief Tells the sensor to perform a soft reset.
    * @return True if the command succeeded, false otherwise.
    * @note This performs an i2c write operation.
    */
   auto reset() noexcept -> bool;

   /**
    * @brief Sets the Measurement mode for the SHT45 sensor.
    *
    * @return An expected type that either contains a tuple of the temperature and relative
    * humidity values or an error code. The first element of the tuple is the temperature;
    * the second is the relative humidtiy.
    *
    * @note This performs an i2c read operation.
    */
   [[nodiscard]] auto read() noexcept -> std::expected<Measurement, Error>;

 private:
   /**
    * @brief Calculates the temperature from the integral value sent from the sensor.
    * @return The temperature in degrees [C].
    */
   [[nodiscard]] static constexpr auto calc_temp(std::uint16_t value) noexcept -> float;

   /**
    * @brief Calculates the relative humidity from the integral value sent from the sensor.
    * @return The relative humidity as a percentage.
    */
   [[nodiscard]] static constexpr auto calc_rh(std::uint16_t value) noexcept -> float;

   /**
    * @brief Parses the byte buffer sent from the sensor.
    *
    * @return An expected type that either contains a tuple of the temperature and relative
    * humidity values or an error code. The first element of the tuple is the temperature;
    * the second is the relative humidtiy.
    */
   [[nodiscard]] static constexpr auto parse(std::span<const std::byte> buffer) noexcept
      -> std::expected<Measurement, Error>;

   /**
    * @brief Sends a command byte to the sensor.
    *
    * @return An expected type that is either an integer representing the number of bytes
    * successfully written or an I2C communication error code.
    *
    * @note This is a lightweight wrapper around the pico-sdk function calls.
    */
   auto i2c_write(std::byte command) noexcept -> ptl::i2c::Controller::Expected<void>;

   /**
    * @brief Sends a command byte to the sensor.
    *
    * @return An expected type that is either an integer representing the number of bytes
    * successfully written or an I2C communication error code.
    *
    * @note This is a lightweight wrapper around the pico-sdk function calls.
    */
   auto i2c_read(std::span<std::byte, message_size_bytes> buffer) noexcept
      -> ptl::i2c::Controller::Expected<void>;

 private:
   // Reference to the i2c instance.
   ptl::i2c::Controller i2c_controller_;

   // Measurment mode.
   MeasurementMode mode_;
};

} // namespace ptl::devices::i2c
