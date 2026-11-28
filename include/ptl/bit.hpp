/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/type_traits.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

namespace ptl
{

template <typename T>
concept byte_representable = any_of<std::remove_cvref_t<T>, std::byte, std::uint8_t, unsigned char>;

template <typename T>
concept integral_or_enum = std::integral<T> or std::is_enum_v<T>;

/**
 * @brief Alias for a std::array of std::byte with size N.
 */
template <std::size_t N>
using ByteArray = std::array<std::byte, N>;

/**
 * @brief Cast a signed integral to an unsigned integral of the same width.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto to_unsigned(T val) noexcept
   requires(not std::same_as<T, bool>)
{
   return static_cast<std::make_unsigned_t<T>>(val);
}

/**
 * @brief Cast an unsigned integral to a signed integral of the same width.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto to_signed(T val) noexcept
   requires(not std::same_as<T, bool>)
{
   return static_cast<std::make_signed_t<T>>(val);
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
   return [&]<std::size_t... I>(std::index_sequence<I...>)
   {
      return std::bit_cast<T>(ByteArray<sizeof(T)>{bytes[I]...});
   }(std::make_index_sequence<sizeof(T)>{});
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
   [&]<std::size_t... I>(std::index_sequence<I...>)
   {
      const auto array = std::bit_cast<ByteArray<sizeof(T)>>(value);
      ((out[I] = array[I]), ...);
   }(std::make_index_sequence<sizeof(T)>{});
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
[[nodiscard]] constexpr auto to_bytes(T const& value) noexcept -> ByteArray<sizeof(T)>
   requires std::is_trivially_copyable_v<T>
{
   return std::bit_cast<ByteArray<sizeof(T)>>(value);
}

/**
 * @brief Views the characters of a string as bytes.
 *
 * A string literal passed directly converts to a std::string_view, so its terminating null is not
 * included.
 *
 * @param str The string to view. The returned span refers to its characters.
 * @return A view of the string's characters as bytes.
 */
[[nodiscard]] inline auto as_bytes(std::string_view str) noexcept -> std::span<const std::byte>
{
   return std::as_bytes(std::span{str});
}

/**
 * @brief Views the elements of a span as bytes. Forwards to std::as_bytes.
 *
 * @param s The span to view.
 * @return A view of the span's elements as bytes, with a static extent if @p s has one.
 */
template <typename T, std::size_t N>
[[nodiscard]] auto as_bytes(std::span<T, N> s) noexcept
{
   return std::as_bytes(s);
}

/**
 * @brief Left shifts an integral.
 *
 * Protects against shift count overflow, where the shift amount is larger than the bit width of the
 * type.
 *
 * Unlike the right shift operator, this does not participate in integral promotion,
 *
 * Partial implementation from P3793R1
 * link: https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3793r1.html
 *
 * @param x The value to shift.
 * @param s The number of bits to shift by.
 * @return If s < width<T>, then x << s. Otherwise 0.
 */
template <std::integral T, std::integral S>
[[nodiscard]] constexpr auto shl(T x, S s) noexcept -> T
{
   // static constexpr auto width =
   //    static_cast<S>(std::numeric_limits<std::make_unsigned_t<T>>::digits);
   // return s < width ? static_cast<T>(x << s) : T{0};
   return x << s;
}

/**
 * @brief Right shifts an integral.
 *
 * Protects against shift count overflow, where the shift amount is larger than the bit width of the
 * type.
 *
 * Unlike the right shift operator, this does not participate in integral promotion,
 *
 * This is a partial implementation from P3793R1.
 * link: https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3793r1.html
 *
 *
 * @param x The value to shift.
 * @param s The number of bits to shift by.
 * @return  If s < width<T>, then this returns x >> s. If s >= width<T>, then this returns either -1
 * if x is negative or 0 if x is non-negative.
 */
template <std::integral T, std::integral S>
[[nodiscard]] constexpr auto shr(T x, S s) noexcept -> T
{
   // static constexpr auto width =
   //    static_cast<S>(std::numeric_limits<std::make_unsigned_t<T>>::digits);
   // return s < width ? static_cast<T>(x >> s) : static_cast<T>(x < 0 ? -1 : 0);
   return x >> s;
}

/**
 * @brief Creates a bit mask with selected bits set to 1.
 *
 * @param indices All indices of the bits to set to 1.
 * @return An integral value with all selected bits set to 1.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto bit_mask(std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return (... | (shl(static_cast<T>(1), indices)));
}

/**
 * @brief Masks the specified bits of a given value.
 *
 * The specified bit indices are set to 1, while all other bits are zero.
 *
 * @param value The variable to apply the mask.
 * @param indices The indices of the bits to build the mask from.
 *
 * @return A new integral value from the masked bits of the input.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto bits_at(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return bit_mask<T>(indices...) & value;
}

/**
 * @brief Sets the selected bits of an integral value to 0.
 *
 * @param value The input.
 * @param indices The indices of the bits to clear.
 *
 * @return A new integral with the selected bits of the input value set to 0.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto clear_bits(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return value & static_cast<T>(~bit_mask<T>(indices...));
}

/**
 * @brief Sets the selected bits of an integral value to 1.
 *
 * @param value The input.
 * @param indices The indices of the bits to set to 1.
 *
 * @return A new integral with the selected bits of the input value set to 1.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto set_bits(T value, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return value | bit_mask<T>(indices...);
}

/**
 * @brief Sets the selected bits of an integral value to 1 if a condition is true.
 *
 * @param value The input.
 * @param condition Only sets the bits to 1 if this is true.
 * @param indices The indices of the bits to set to 1.
 *
 * @return If condition is true, a new integral with the selected bits of the input value set to 1.
 * If condition is false, then this function forwards the input and does nothing.
 */
template <integral_or_enum T>
[[nodiscard]]
constexpr auto set_bits_if(T value, bool condition, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return condition ? set_bits(value, indices...) : value;
}

/**
 * @brief Sets the selected bits of an integral value to 0 if a condition is true.
 *
 * @param value The input.
 * @param condition Only sets the bits to 0 if this is true.
 * @param indices The indices of the bits to set to 0.
 *
 * @return If condition is true, a new integral with the selected bits of the input value set to 0.
 * If condition is false, then this function forwards the input and does nothing.
 */
template <integral_or_enum T>
[[nodiscard]]
constexpr auto clear_bits_if(T value, bool condition, std::integral auto... indices) noexcept -> T
   requires(sizeof...(indices) > 0)
{
   return condition ? clear_bits(value, indices...) : value;
}

/**
 * @brief Creats an integral mask with the specified bytes set to ones.
 *
 * @param indices The indices of the bytes to set to 0b11111111
 * @return A new mask with the specified bytes set.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto byte_mask(std::integral auto... indices) noexcept -> T
   requires((sizeof...(indices) > 0))
{
   assert((... && (indices < sizeof(T))));

   auto bytes = ByteArray<sizeof(T)>{};
   ((bytes[indices] = std::byte{0xFF}), ...);
   return std::bit_cast<T>(bytes);
}

/**
 * @brief Gets a new integral value from the masked bytes of the input.
 *
 * @param value The input value.
 * @param indices The byte indices to mask with 0b11111111.
 *
 * @return A new integral value from the masked bytes of the input.
 */
template <integral_or_enum T>
[[nodiscard]] constexpr auto bytes_at(T value, std::integral auto... indices) noexcept -> T
   requires((sizeof...(indices) > 0))
{
   assert((... && (indices < sizeof(T))));
   return byte_mask<T>(indices...) & value;
}

} // namespace ptl
