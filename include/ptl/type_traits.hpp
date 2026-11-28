/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <concepts>
#include <type_traits>

namespace ptl
{

template <typename T, typename... Ts>
inline constexpr bool any_of = (... || std::same_as<T, Ts>);


} // namespace ptl
