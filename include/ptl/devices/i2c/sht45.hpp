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
#include "ptl/i2c/i2c_error.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace ptl::devices::i2c
{

/**
 * @brief Represents an SHT45 temperature and humidity sensor from Sensirion.
 *
 * @tparam I2c The I2C controller the sensor is connected to, such as ptl::I2c<0>. It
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
    * @brief A type that holds a value on success or an i2c error on failure.
    *
    * A measurement that fails its CRC check is reported as I2cErrorCode::crc_check_failed.
    */
   template <typename T>
   using Expected = I2cExpected<T>;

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
    * @brief Tells the sensor to begin measuring the temperature and humidity.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    * @note This performs an i2c write operation.
    */
   auto measure() noexcept -> Expected<void> { return i2c_write(static_cast<std::byte>(mode_)); }

   /**
    * @brief Tells the sensor to perform a soft reset.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    * @note This performs an i2c write operation.
    */
   auto reset() noexcept -> Expected<void> { return i2c_write(cmd_soft_reset); }

   /**
    * @brief Reads the measurement started by measure().
    *
    * @return The temperature and relative humidity on success, otherwise an error indicating why
    * the read failed. A measurement that fails its CRC check is reported as
    * I2cErrorCode::crc_check_failed.
    *
    * @note This performs an i2c read operation.
    */
   [[nodiscard]] auto read() noexcept -> Expected<Measurement>
   {
      auto buffer = std::array<std::byte, message_size_bytes>{};
      return I2c::read_for(address, std::span{buffer}, transfer_timeout)
         .and_then([&] { return parse(buffer); });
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
    * @return The temperature and relative humidity, or I2cErrorCode::crc_check_failed if either
    * CRC does not match.
    */
   [[nodiscard]] static constexpr auto parse(std::span<const std::byte> buffer) noexcept
      -> Expected<Measurement>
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
         return std::unexpected{I2cError{
            .code = I2cErrorCode::crc_check_failed, .bytes_transferred = buffer.size()}};
      }

      return Measurement{
         .temperature = calc_temp(big_to_native(from_bytes<std::uint16_t>(temp_data))),
         .relative_humidity = calc_rh(big_to_native(from_bytes<std::uint16_t>(rh_data)))};
   }

   /**
    * @brief Sends a command byte to the sensor.
    * @return An empty std::expected on success, otherwise an error indicating why the write failed.
    */
   auto i2c_write(std::byte command) noexcept -> Expected<void>
   {
      return I2c::write_for(address, std::array{command}, transfer_timeout);
   }

 private:
   // Measurement mode.
   MeasurementMode mode_{MeasurementMode::high_precision_noheat};
};

} // namespace ptl::devices::i2c
