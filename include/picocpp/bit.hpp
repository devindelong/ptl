/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <pico/error.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <type_traits>

namespace picocpp
{

/**
 * @brief Alias for a std::array of std::byte of size N.
 */
template <std::size_t N>
using byte_array = std::array<std::byte, N>;

/**
 * @brief
 * @param bit_position
 * @return
 */
template <std::integral T = std::size_t>
[[nodiscard]] constexpr auto bitval(std::integral auto index) noexcept -> T
{
   return static_cast<T>(1) << index;
}

/**
 * @brief
 * @param bit_position
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto bitval(T value, std::integral auto index) noexcept -> T
{
   return bitval(index) & value;
}

/**
 * @brief
 * @param bit_position
 * @return
 */
template <std::unsigned_integral T = std::size_t>
[[nodiscard]] constexpr auto select_bits(std::integral auto... bits) noexcept -> T
{
   return (bitval<T>(bits) | ...);
}

/**
 * @brief Convert an array of bytes to an object.
 */
template <std::endian Endian, typename T>
[[nodiscard]] constexpr auto from_bytes_as(std::span<const std::byte, sizeof(T)> bytes) noexcept
   -> T
   requires std::is_trivially_copyable_v<T>
{
   [[indeterminate]] byte_array<sizeof(T)> arr;
   if constexpr (std::endian::native != Endian)
   {
      std::ranges::reverse_copy(bytes, arr.begin());
   }
   else
   {
      std::ranges::copy(bytes, arr.begin());
   }
   return std::bit_cast<T>(arr);
}

/**
 * @brief Convert an object to an array of bytes.
 */
template <std::endian Endian, typename T>
[[nodiscard]] constexpr auto to_bytes_as(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   auto arr = std::bit_cast<byte_array<sizeof(T)>>(value);
   if constexpr (std::endian::native != Endian)
   {
      std::ranges::reverse(arr);
   }
   return arr;
}

/**
 * @brief Convert an array of bytes to an object.
 */
template <typename T>
[[nodiscard]] constexpr auto from_bytes(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::native, T>(bytes);
}

/**
 * @brief Convert an object to an array of bytes.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::native>(value);
}

/**
 * @brief Convert an array of bytes to an object.
 */
template <typename T>
[[nodiscard]]
constexpr auto from_bytes_little(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::little, T>(bytes);
}

/**
 * @brief Convert an object to an array of bytes.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes_little(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::little>(value);
}

/**
 * @brief Convert an array of bytes to an object.
 */
template <typename T>
[[nodiscard]]
constexpr auto from_bytes_big(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::big, T>(bytes);
}

/**
 * @brief Convert an object to an array of bytes.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes_big(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::big>(value);
}

} // namespace picocpp
