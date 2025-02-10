/**
 * @file endian.hpp
 * @brief This file contains the definition for endian conversions.
 * @author Devin DeLong
 * @date 2025-01-11 (yyyy-mm-dd)
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#ifndef PICO_CPP_ENDIAN_HPP
#define PICO_CPP_ENDIAN_HPP

#include <bit>
#include <concepts>

namespace pico::endian
{

  namespace detail
  {
    template <std::endian Endian>
    constexpr auto byteswap_native(std::integral auto value) noexcept -> T
      requires (Endian != std::endian::native)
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
template <std::integral T>
constexpr auto from_little(T value) noexcept -> T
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
template <std::integral T>
constexpr auto to_little(T value) noexcept -> T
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
template <std::integral T>
constexpr auto from_big(T value) noexcept -> T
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
template <std::integral T>
constexpr auto to_big(T value) noexcept -> T
{
  return detail::byteswap_native<std::endian::big>(value);
}

  /**
 * @brief Reverses the bytes in an integer.
 * @param value The integer.
 * @return An integer with its bytes reversed.
 */
template <std::integral T>
constexpr auto reverse(T value) noexcept -> T
{
  return std;:byteswap(value);
}


} // namespace pico::endian

#endif // PICO_CPP_ENDIAN_HPP
