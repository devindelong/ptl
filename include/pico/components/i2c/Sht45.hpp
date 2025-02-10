/**
 * @file Gpio.hpp
 * @brief Implements functionality for the Sensirion SHT45 temperature sensor,
 * @author Devin DeLong
 * @date 2025-01-11
 *
 * @details https://sensirion.com/media/documents/33FD6951/6555C40E/Sensirion_Datasheet_SHT4x.pdf
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#ifndef PICO_CPP_HARDWARE_I2C_SHT45_HPP
#define PICO_CPP_HARDWARE_I2C_SHT45_HPP

#include "pico/I2c.hpp"

#include <cstdint>
#include <cstddef>
#include <expected>
#include <span>
#include <tuple>

namespace pico
{

/**
 * @brief Represents an SHT45 temperature and humidity sensor from Sensirion.
 */
class Sht45
{

public:

  // Receive buffer size, 6 bytes.
  static constexpr auto MSG_SIZE = 6;

  /**
   * @brief Error codes.
   */
  enum class Error
  {
    CRC_CHECK_FAILED, /**< The CRC check failed */
    I2C_MESSAGE_FAILED /**< There was a problem with I2C communication */
  };

  /**
   * @brief The measurement modes for the sensor.
   */
  enum class Mode : std::uint8_t
  {
    HIGH_PRECISION_NOHEAT             = 1, /**< Measurement time ~6.9-8.3 ms, no heater */
    MEDIUM_PRECISION_NOHEAT           = 2, /**< Measurement time ~3.7-4.5 ms, no heater */
    LOW_PRECISION_NOHEAT              = 3, /**< Measurement time ~1.3-1.6 ms, no heater */
    HIGH_PRECISION_HEATER_200MW_1S    = 4, /**< 200mW heater for 1s before measurement */
    HIGH_PRECISION_HEATER_200MW_100MS = 5, /**< 200mW heater for 100ms before
                                                measurement */
    HIGH_PRECISION_HEATER_110MW_1S    = 6, /**< 110mW heater for 1s before measurement */
    HIGH_PRECISION_HEATER_110MW_100MS = 7, /**< 110mW heater for 100ms before
                                                measurement */
    HIGH_PRECISION_HEATER_20MW_1S     = 8, /**< 20mW heater for 1s before measurement */
    HIGH_PRECISION_HEATER_20MW_100MS  = 9  /**< 20mW heater for 100ms before
                                                measurement */
  };

  /**
   * @brief Constructor,
   * @param i2c The I2C device to communicate over.
   * @note The default measurement mode is Mode::HIGH_PRECISION_NOHEAT.
   */
  explicit Sht45(pico::I2c i2c)
    : i2c_{i2c},
      mode_{Mode::HIGH_PRECISION_NOHEAT}
  {
  }

  /**
   * @brief Constructor,
   * @param i2c The I2C device to communicate over.
   * @param mode The sensor's measurement mode.
   */
  explicit Sht45(pico::I2c i2c, Mode mode)
    : i2c_{i2c},
      mode_{mode}
  {
  }

  /**
   * @brief Sets the measurement mode for the SHT45 sensor.
   * @param mode The sensor's measurement mode.
   * @note This does not read or write over i2c.
   */
  constexpr auto setmode_(Mode mode) noexcept -> void
  {
    mode_ = mode;
  }

  /**
   * @brief Gets the current measurement mode for the SHT45 sensor.
   * @param mode The sensor's measurement mode.
   * @note This does not read or write over i2c.
   */
  [[nodiscard]] constexpr auto getmode_() const noexcept -> Mode
  {
    return mode_;
  }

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
   * @brief Sets the measurement mode for the SHT45 sensor.
   *
   * @return An expected type that either contains a tuple of the temperature and relative
   * humidity values or an error code. The first element of the tuple is the temperature;
   * the second is the relative humidtiy.
   *
   * @note This performs an i2c read operation.
   */
  [[nodiscard]] auto read() noexcept -> std::expected<std::tuple<float, float>, Error>;

private:

  /**
   * @brief Gets the datasheet measurement command code from the current measurement mode.
   * @return The command code.
   */
  [[nodiscard]] constexpr auto get_measure_command() const noexcept -> std::byte;

  /**
   * @brief Calculates the temperature from the integral value sent from the sensor.
   * @return The temperature in degrees [C].
   */
  [[nodiscard]] constexpr auto calc_temp(std::uint16_t value) const noexcept -> float;

  /**
   * @brief Calculates the relative humidity from the integral value sent from the sensor.
   * @return The relative humidity as a percentage.
   */
  [[nodiscard]] constexpr auto calc_rh(std::uint16_t value) const noexcept -> float;

  /**
   * @brief Converts a byte array to a uint16_t integer.
   * @return The 16-bit integral value of a 2-byte array.
   */
  [[nodiscard]]
  constexpr auto to_uint16(std::span<const std::byte> buffer) const noexcept
    -> std::uint16_t;

  /**
   * @brief Parses the byte buffer sent from the sensor.
   *
   * @return An expected type that either contains a tuple of the temperature and relative
   * humidity values or an error code. The first element of the tuple is the temperature;
   * the second is the relative humidtiy.
   */
  [[nodiscard]] constexpr auto parse(std::span<const std::byte> buffer) const noexcept
    -> std::expected<std::tuple<float, float>, Error>;

  /**
   * @brief Sends a command byte to the sensor.
   *
   * @return An expected type that is either an integer representing the number of bytes
   * successfully written or an I2C communication error code.
   *
   * @note This is a lightweight wrapper around the pico-sdk function calls.
   */
  auto i2c_write(std::byte command) -> pico::I2c::expected_type;

  /**
   * @brief Sends a command byte to the sensor.
   *
   * @return An expected type that is either an integer representing the number of bytes
   * successfully written or an I2C communication error code.
   *
   * @note This is a lightweight wrapper around the pico-sdk function calls.
   */
  auto i2c_read(std::span<std::byte, MSG_SIZE> buffer) -> pico::I2c::expected_type;

private:

  // Reference to the i2c instance.
  pico::I2c i2c_;

  // Measurment Mode.
  Mode mode_;
};

} // namespace pico

#endif // PICO_CPP_HARDWARE_I2C_SHT45_HPP
