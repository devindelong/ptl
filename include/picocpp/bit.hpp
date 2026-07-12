/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <climits>
#include <pico/error.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <span>
#include <type_traits>

namespace picocpp
{

/**
 * @brief Alias for a std::array of std::byte with size N.
 */
template <std::size_t N>
using byte_array = std::array<std::byte, N>;

/**
 * @brief
 *
 * @param indices All indices of the bits to set to 1.
 *
 * @return An integral value with all selected bits set to 1.
 */
template <std::integral T>
[[nodiscard]] constexpr auto bit_mask(std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return (... | (static_cast<T>(1) << indices));
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto bits_at(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return bit_mask<T>(value, indices...) & value;
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto clear_bits(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return value & static_cast<T>(~bit_mask<T>(indices...));
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto set_bits(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return value | bit_mask<T>(indices...);
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]]
constexpr auto set_bits_if(T value, bool condition, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return condition ? set_bits(value, indices...) : value;
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto shift_left(T value, std::integral auto count) noexcept -> T
{
   return static_cast<T>(value << count);
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto shift_right(T value, std::integral auto count) noexcept -> T
{
   return static_cast<T>(value >> count);
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto byte_mask(std::integral auto... indices) noexcept -> T
   requires((sizeof...(indices) > 0))
{
   assert((... && (indices < sizeof(T))));

   auto bytes = byte_array<sizeof(T)>{};
   ((bytes[indices] = std::byte{0xFF}), ...);
   return std::bit_cast<T>(bytes);
}

/**
 * @brief
 *
 * @param
 * @param
 *
 * @return
 */
template <std::integral T>
[[nodiscard]] constexpr auto bytes_at(T value, std::integral auto... indices) noexcept
   -> byte_array<sizeof...(indices)>
   requires((sizeof...(indices) > 0))
{
   assert((... && (indices < sizeof(T))));

   const auto bytes = std::bit_cast<byte_array<sizeof(T)>>(value);
   return {bytes[indices]...};
}

/**
 * @brief Converts an array of bytes with a given endian format to an object of type T with native
 * endian format.
 *
 * If the endian format of the bytes is not the same as the native system format, then the bytes in
 * the array will be reversed before constructing the object of type T.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam Endian The endian format of the byte array
 * @tparam T The type to construct.
 *
 * @param bytes A byte array to convert to an object of type T.
 *
 * @return The endian-converted object representation of the byte array.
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
 * @brief Converts an object with a given endian format to an array of bytes in native endian
 * format.
 *
 * If the endian format of the object is not the same as the native system format, then the bytes
 * in the returned array will be reversed.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam Endian The endian format of the object.
 * @tparam T The type to convert to a byte array.
 *
 * @param value An object of type T to convert to a byte array.
 *
 * @return The endian-converted byte array representation of the object.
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
 * @brief Converts an object with a given endian format to an array of bytes in native endian
 * format.
 *
 * If the endian format of the object is not the same as the native system format, then the bytes
 * in the returned array will be reversed. This overload writes to an out param instead of returning
 * an array of bytes. This is useful if one needs to construct a byte buffer from multiple objects.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam Endian The endian format of the object.
 * @tparam T The type to convert to a byte array.
 *
 * @param value An object of type T to convert to a byte array.
 * @param out The endian-converted byte array representation of the object.
 */
template <std::endian Endian, typename T>
constexpr auto to_bytes_as(T const& value, std::span<std::byte, sizeof(T)> out) noexcept -> void
   requires std::is_trivially_copyable_v<T>
{
   auto arr = std::bit_cast<byte_array<sizeof(T)>>(value);
   if constexpr (std::endian::native != Endian)
   {
      std::ranges::reverse_copy(arr, out.begin());
   }
   else
   {
      std::ranges::copy(arr, out.begin());
   }
}

/**
 * @brief Converts an array of bytes to an object of type T.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to construct.
 * @param bytes A byte array to convert to an object of type T.
 * @return The object representation of the byte array.
 */
template <typename T>
[[nodiscard]] constexpr auto from_bytes(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::native, T>(bytes);
}

/**
 * @brief Converts an object to an array of bytes.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @return The byte array representation of the object.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::native>(value);
}

/**
 * @brief Converts an object to an array of bytes.
 *
 * This overload writes to an out param instead of returning an array of bytes. This is useful if
 * one needs to construct a byte buffer from multiple objects.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @param out The byte array representation of the object.
 */
template <typename T>
constexpr auto to_bytes(T const& value, std::span<std::byte, sizeof(T)> out) noexcept -> void
   requires std::is_trivially_copyable_v<T>
{
   to_bytes_as<std::endian::native>(value, out);
}

/**
 * @brief Converts an array of bytes in little endian format to an object of type T with native
 * endian format.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to construct.
 * @param bytes A byte array to convert to an object of type T.
 * @return The endian-converted object representation of the byte array.
 */
template <typename T>
[[nodiscard]]
constexpr auto from_bytes_little(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::little, T>(bytes);
}

/**
 * @brief Converts an object in little endian format to an array of bytes in native endian format.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @return The endian-converted byte array representation of the object.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes_little(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::little>(value);
}

/**
 * @brief Converts an object in little endian format to an array of bytes in native endian format.
 *
 * This overload writes to an out param instead of returning an array of bytes. This is useful if
 * one needs to construct a byte buffer from multiple objects.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @param out The endian-converted byte array representation of the object.
 */
template <typename T>
constexpr auto to_bytes_little(T const& value, std::span<std::byte, sizeof(T)> out) noexcept -> void
   requires std::is_trivially_copyable_v<T>
{
   to_bytes_as<std::endian::little>(value, out);
}

/**
 * @brief Converts an array of bytes in big endian format to an object of type T with native
 * endian format.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to construct.
 * @param bytes A byte array to convert to an object of type T.
 * @return The endian-converted object representation of the byte array.
 */
template <typename T>
[[nodiscard]]
constexpr auto from_bytes_big(std::span<const std::byte, sizeof(T)> bytes) noexcept -> T
   requires std::is_trivially_copyable_v<T>
{
   return from_bytes_as<std::endian::big, T>(bytes);
}

/**
 * @brief Converts an object in big endian format to an array of bytes in native endian format.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @return The endian-converted byte array representation of the object.
 */
template <typename T>
[[nodiscard]] constexpr auto to_bytes_big(T const& value) noexcept -> byte_array<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return to_bytes_as<std::endian::big>(value);
}

/**
 * @brief Converts an object in big endian format to an array of bytes in native endian format.
 *
 * This overload writes to an out param instead of returning an array of bytes. This is useful if
 * one needs to construct a byte buffer from multiple objects.
 *
 * The type T must meet the requirements of std::is_trivially_copyable_v.
 *
 * @tparam T The type to convert to a byte array.
 * @param value An object of type T to convert to a byte array.
 * @param out The endian-converted byte array representation of the object.
 */
template <typename T>
constexpr auto to_bytes_big(T const& value, std::span<std::byte, sizeof(T)> out) noexcept -> void
   requires std::is_trivially_copyable_v<T>
{
   to_bytes_as<std::endian::big>(value, out);
}

} // namespace picocpp
