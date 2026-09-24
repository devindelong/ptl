/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/system.hpp"

#include <cstdint>
#include <limits>

namespace picocpp
{

using gpio_register_type = std::uint32_t;

inline constexpr auto gpio_register_bits = std::numeric_limits<gpio_register_type>::digits;

// Constants to check for high register usage.
inline constexpr auto num_gpio_registers =
   std::size_t{system::num_bank0_gpios > gpio_register_bits ? 2 : 1};

inline constexpr auto has_high_gpio_register = bool{num_gpio_registers == 2};
} // namespace picocpp
