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

///
/// Concepts
///

// All that is currently needed.
using GpioIndex = std::uint32_t;

// Concept to check if the gpio number is valid.
template <GpioIndex Gpio>
concept valid_gpio_index = std::cmp_less(Gpio, system::num_bank0_gpios);

// Concept to check if all gpio numbers in the goupp are valid.
template <GpioIndex... Gpios>
concept all_valid_gpio_indices = (... and valid_gpio_index<Gpios>);

///
/// Traits
///

template <GpioIndex Gpio>
   requires valid_gpio_index<Gpio>
struct GpioTraits
{
   static constexpr auto index = Gpio;
   static constexpr auto in_low_register = bool{Gpio < gpio_register_bits};
   static constexpr auto in_high_register = bool{Gpio >= gpio_register_bits};
   static constexpr auto bit = std::uint8_t{Gpio % gpio_register_bits};
   static constexpr auto bit_mask = std::uint32_t{1} << bit;
};

template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_low_register = (... or GpioTraits<Gpios>::in_low_register);

template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_high_register = (... or GpioTraits<Gpios>::in_high_register);

template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_low_register = (... and GpioTraits<Gpios>::in_low_register);

template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_high_register = (... and GpioTraits<Gpios>::in_high_register);

} // namespace picocpp
