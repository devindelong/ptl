/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/gpio/constants.hpp"
#include "picocpp/system.hpp"

#include <cstdint>
#include <utility>

namespace picocpp
{

// ------------------------------------------------------------------------------------
// Concepts
// ------------------------------------------------------------------------------------

/**
 * @brief The type used for GPIO numbers.
 */
using GpioIndex = std::uint32_t;

/**
 * @brief Checks if the GPIO index is within the valid range.
 * @tparam Gpio The GPIO number.
 */
template <GpioIndex Gpio>
concept valid_gpio_index = std::cmp_less(Gpio, system::num_bank0_gpios);

/**
 * @brief Checks if the list of GPIO indeices are within the valid range.
 * @tparam Gpios The GPIO numbers.
 */
template <GpioIndex... Gpios>
concept all_valid_gpio_indices = (... and valid_gpio_index<Gpios>);

// ------------------------------------------------------------------------------------
// Traits
// ------------------------------------------------------------------------------------

/**
 * @brief Properties about the GPIO index.
 *
 * SIO splits the GPIOs into 32-bit registers: GPIOs 0 to 31 are in the low register, and
 * GPIOs 32 and above (RP2350B only) are in the high register.
 *
 * @tparam Gpio The GPIO number.
 */
template <GpioIndex Gpio>
   requires valid_gpio_index<Gpio>
struct GpioTraits
{
   /// The GPIO number.
   static constexpr auto index = Gpio;

   /// True if the GPIO is in the low register (GPIOs 0 to 31).
   static constexpr auto in_low_register = bool{Gpio < gpio_register_bits};

   /// True if the GPIO is in the high register (GPIOs 32 and above).
   static constexpr auto in_high_register = bool{Gpio >= gpio_register_bits};

   /// The GPIO's bit position within its register.
   static constexpr auto bit = std::uint8_t{Gpio % gpio_register_bits};

   /// The GPIO's bit mask within its register.
   static constexpr auto bit_mask = std::uint32_t{1} << bit;
};

/**
 * @brief True if at least one GPIO in @p Gpios is in the low register.
 * @tparam Gpios The GPIO numbers.
 */
template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_low_register = (... or GpioTraits<Gpios>::in_low_register);

/**
 * @brief True if at least one GPIO in @p Gpios is in the high register.
 * @tparam Gpios The GPIO numbers.
 */
template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_high_register = (... or GpioTraits<Gpios>::in_high_register);

/**
 * @brief True if every GPIO in @p Gpios is in the low register.
 * @tparam Gpios The GPIO numbers.
 */
template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_low_register = (... and GpioTraits<Gpios>::in_low_register);

/**
 * @brief True if every GPIO in @p Gpios is in the high register.
 * @tparam Gpios The GPIO numbers.
 */
template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_high_register = (... and GpioTraits<Gpios>::in_high_register);

} // namespace picocpp
