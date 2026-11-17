/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <type_traits>
#include <utility>

namespace ptl
{

/**
 * @brief Generate a LUT at compile-time.
 *
 * This can only be called in a constant expression, so the table is never built at run time.
 *
 * @tparam N The size of the LUT known at compile time.
 * @tparam Generator A callable of the form generator(size_t).
 *
 * @param func The callable function used to generate the LUT.
 * @return The LUT as a std::array<N, decltype(func(size_t))>.
 */
template <
   std::size_t N,
   typename Generator,
   typename ReturnType = std::array<std::invoke_result_t<Generator, std::size_t>, N>>
[[nodiscard]] consteval auto
make_lut(Generator&& func) noexcept(std::is_nothrow_invocable_v<Generator, std::size_t>)
   -> ReturnType
{
   auto lut = ReturnType{};
   std::ranges::transform(std::views::iota(0uz, N), lut.begin(), std::forward<Generator>(func));
   return lut;
}
} // namespace ptl
