/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <array>
#include <bit>
#include <concepts>

namespace picocpp
{

namespace detail
{
template <std::endian Endian>
constexpr auto byteswap_native(std::integral auto value) noexcept -> std::integral auto
{
   if constexpr (std::endian::native != Endian)
   {
      return std::byteswap(value);
   }
   return value;
}
} // namespace detail

/**
 * @brief Converts a little-endian integer to the native endian format.
 * @param value The integer to convert.
 *
 * @return If the native endian-ness is not little endian, then this returns an integer
 * with the reversed bytes from value. Otherwise returns value unchanged.
 */
constexpr auto from_little_endian(std::integral auto value) noexcept -> std::integral auto
{
   return detail::byteswap_native<std::endian::little>(value);
}

/**
 * @brief Converts from the native endian format to little-endian.
 * @param value The integer to convert.
 *
 * @return If the native endian-ness is not little endian, then this returns an integer
 * with the reversed bytes from value. Otherwise returns value unchanged.
 */
constexpr auto to_little_endian(std::integral auto value) noexcept -> std::integral auto
{
   return detail::byteswap_native<std::endian::little>(value);
}

/**
 * @brief Converts a big-endian integer to the native endian format.
 * @param value The integer to convert.
 *
 * @return If the native endian-ness is not big endian, then this returns an integer with
 * the reversed bytes from value. Otherwise returns value unchanged.
 */
constexpr auto from_big_endian(std::integral auto value) noexcept -> std::integral auto
{
   return detail::byteswap_native<std::endian::big>(value);
}

/**
 * @brief Converts from the native endian format to big-endian.
 * @param value The integer to convert.
 *
 * @return If the native endian-ness is not big endian, then this returns an integer
 * with the reversed bytes from value. Otherwise returns value unchanged.
 */
constexpr auto to_big_endian(std::integral auto value) noexcept -> std::integral auto
{
   return detail::byteswap_native<std::endian::big>(value);
}

/**
 * @brief Reverses the bytes in an integer.
 * @param value The integer.
 * @return An integer with its bytes reversed.
 */
constexpr auto endian_reverse(std::integral auto value) noexcept -> std::integral auto
{
   return std::byteswap(value);
}

} // namespace picocpp
