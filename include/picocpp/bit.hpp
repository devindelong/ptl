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

namespace picocpp
{

/**
 * @brief
 * @param bit_position
 * @return
 */
[[nodiscard]] constexpr auto bit_value(std::size_t index) noexcept -> std::size_t
{
   return 1uz << index;
}
} // namespace picocpp
