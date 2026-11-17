/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "ptl/algorithm.hpp"
#include "ptl/bit.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>

namespace ptl
{

// ---------------------------------------------------------------------------------------
// CRC-8 policies
// ---------------------------------------------------------------------------------------
//
// "CRC-8" is a family of checksums that do not agree with each other. Each one is described by
// the same few parameters, and a policy is a struct that holds them:
//
//    polynomial   The divisor, without its x^8 term.
//    initial      The value the CRC starts from.
//    reflected    False if each byte is processed most significant bit first. True if it is
//                 processed least significant bit first, which also bit-reverses the result.
//    final_xor    A value XORed into the result at the end.
//    check        The CRC of the ASCII string "123456789", used to test the implementation.
//
// The names and parameters below are from the RevEng "Catalogue of parametrised CRC algorithms".

/**
 * @brief Checks that a type holds the parameters of a CRC-8.
 */
template <typename P>
concept crc8_policy = requires {
   { P::polynomial } -> std::convertible_to<std::uint8_t>;
   { P::initial } -> std::convertible_to<std::uint8_t>;
   { P::reflected } -> std::convertible_to<bool>;
   { P::final_xor } -> std::convertible_to<std::uint8_t>;
   { P::check } -> std::convertible_to<std::uint8_t>;
};

namespace crc8
{

/**
 * @brief CRC-8/NRSC-5. Used by Sensirion sensors such as the SHT4x.
 */
struct Nrsc5
{
   static constexpr auto polynomial = std::uint8_t{0x31};
   static constexpr auto initial = std::uint8_t{0xFF};
   static constexpr auto reflected = false;
   static constexpr auto final_xor = std::uint8_t{0x00};
   static constexpr auto check = std::uint8_t{0xF7};
};

/**
 * @brief CRC-8/SMBUS. Used for SMBus packet error checking, and often what plain "CRC-8" means.
 */
struct Smbus
{
   static constexpr auto polynomial = std::uint8_t{0x07};
   static constexpr auto initial = std::uint8_t{0x00};
   static constexpr auto reflected = false;
   static constexpr auto final_xor = std::uint8_t{0x00};
   static constexpr auto check = std::uint8_t{0xF4};
};

/**
 * @brief CRC-8/MAXIM-DOW. Used by 1-Wire devices such as the DS18B20.
 *
 * This has the same polynomial as Nrsc5 but is reflected, so the two give different results.
 */
struct MaximDow
{
   static constexpr auto polynomial = std::uint8_t{0x31};
   static constexpr auto initial = std::uint8_t{0x00};
   static constexpr auto reflected = true;
   static constexpr auto final_xor = std::uint8_t{0x00};
   static constexpr auto check = std::uint8_t{0xA1};
};

/**
 * @brief CRC-8/SAE-J1850. Used on automotive buses.
 */
struct SaeJ1850
{
   static constexpr auto polynomial = std::uint8_t{0x1D};
   static constexpr auto initial = std::uint8_t{0xFF};
   static constexpr auto reflected = false;
   static constexpr auto final_xor = std::uint8_t{0xFF};
   static constexpr auto check = std::uint8_t{0x4B};
};

/**
 * @brief CRC-8/AUTOSAR. Used by AUTOSAR end-to-end protection.
 */
struct Autosar
{
   static constexpr auto polynomial = std::uint8_t{0x2F};
   static constexpr auto initial = std::uint8_t{0xFF};
   static constexpr auto reflected = false;
   static constexpr auto final_xor = std::uint8_t{0xFF};
   static constexpr auto check = std::uint8_t{0xDF};
};

} // namespace crc8

// ---------------------------------------------------------------------------------------
// Crc8
// ---------------------------------------------------------------------------------------

/**
 * @brief Calculates and checks one kind of CRC-8.
 *
 * All members are static, for example Crc8<crc8::Nrsc5>::validate(data, crc).
 *
 * @tparam Policy The parameters of the CRC, such as crc8::Nrsc5.
 */
template <crc8_policy Policy>
class Crc8
{
   /// The number of bits in a byte.
   static constexpr auto bit_count = std::numeric_limits<std::uint8_t>::digits;

   /// The most and least significant bits of a byte.
   static constexpr auto high_bit = std::uint8_t{0x80};
   static constexpr auto low_bit = std::uint8_t{0x01};

   /// How many values a byte can hold, and so how many entries a table has.
   static constexpr auto table_size = std::size_t{std::numeric_limits<std::uint8_t>::max()} + 1;

public:
   /**
    * @brief Calculates the CRC of some bytes.
    * @param data The bytes to check.
    * @return The CRC.
    */
   template <std::ranges::input_range R, typename T = std::ranges::range_value_t<R>>
      requires byte_representable<T>
   [[nodiscard]] static constexpr auto calculate(R&& data) -> T
   {
      // A reflected CRC keeps its working value bit-reversed, so the starting value is too.
      auto crc = Policy::reflected ? reverse_bits_(Policy::initial) : std::uint8_t{Policy::initial};

      for (const auto value : data)
      {
         const auto index = static_cast<std::uint8_t>(crc ^ static_cast<std::uint8_t>(value));
         crc = table_[index];
      }
      return static_cast<T>(crc ^ Policy::final_xor);
   }

   /**
    * @brief Checks some bytes against the CRC that came with them.
    * @param data The bytes to check.
    * @param expected The CRC received with the data.
    * @return True if the CRC of the data matches.
    */
   template <std::ranges::input_range R, typename T = std::ranges::range_value_t<R>>
      requires byte_representable<T>
   [[nodiscard]] static constexpr auto validate(R&& data, T expected) -> bool
   {
      return calculate(data) == expected;
   }

private:
   /**
    * @brief Reverses the order of the bits in a byte, so that 0x31 becomes 0x8C.
    */
   [[nodiscard]] static constexpr auto reverse_bits_(std::uint8_t value) noexcept -> std::uint8_t
   {
      // Swap the two halves, then the pairs within each half, then the bits within each pair.
      value = static_cast<std::uint8_t>((value & 0b1111'0000) >> 4 | (value & 0b0000'1111) << 4);
      value = static_cast<std::uint8_t>((value & 0b1100'1100) >> 2 | (value & 0b0011'0011) << 2);
      value = static_cast<std::uint8_t>((value & 0b1010'1010) >> 1 | (value & 0b0101'0101) << 1);
      return value;
   }

      /**
       * @brief Works out one entry of the table: the CRC of a single byte, one bit at a time.
       *
       * Unreflected: each step shifts the value left. If the bit shifted out of the top was 1, the
       * polynomial is XORed in.
       *
       * Reflected: the same thing mirrored. Each step shifts the value right, and if the bit
       * shifted out of the bottom was 1, the bit-reversed polynomial is XORed in.
       */
   [[nodiscard]] static constexpr auto table_entry_(std::uint8_t value) noexcept -> std::uint8_t
   {
      for ([[maybe_unused]] const auto bit : std::views::iota(0, bit_count))
      {
         if (Policy::reflected)
         {
            const auto shifted = static_cast<std::uint8_t>(value >> 1);
            const auto polynomial = reverse_bits_(Policy::polynomial);
            const auto bit_out = static_cast<bool>(value & low_bit);
            value = bit_out ? static_cast<std::uint8_t>(shifted ^ polynomial) : shifted;
         }
         else
         {
            const auto shifted = static_cast<std::uint8_t>(value << 1);
            const auto polynomial = std::uint8_t{Policy::polynomial};
            const auto bit_out = static_cast<bool>(value & high_bit);
            value = bit_out ? static_cast<std::uint8_t>(shifted ^ polynomial) : shifted;
         }
      }
      return value;
   }

      /// The CRC of every possible byte, so that a message costs one lookup per byte. Entry i is
      /// the CRC of the byte i. There is one table per policy, built at compile time.
      static constexpr auto table_ = make_lut<table_size>(
         [](std::size_t index) { return table_entry_(static_cast<std::uint8_t>(index)); });
   };

// ---------------------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------------------

namespace detail
{

/// The ASCII string "123456789", which every catalogue entry gives the CRC of.
inline constexpr auto crc8_check_data =
   std::array{std::byte{'1'}, std::byte{'2'}, std::byte{'3'}, std::byte{'4'}, std::byte{'5'},
              std::byte{'6'}, std::byte{'7'}, std::byte{'8'}, std::byte{'9'}};

/// Checks a policy's parameters against its catalogue check value.
template <crc8_policy Policy>
inline constexpr auto crc8_passes_check =
   Crc8<Policy>::validate(crc8_check_data, std::byte{Policy::check});

static_assert(crc8_passes_check<crc8::Nrsc5>);
static_assert(crc8_passes_check<crc8::Smbus>);
static_assert(crc8_passes_check<crc8::MaximDow>);
static_assert(crc8_passes_check<crc8::SaeJ1850>);
static_assert(crc8_passes_check<crc8::Autosar>);

// The example from Sensirion's datasheets: the CRC of 0xBE 0xEF is 0x92.
inline constexpr auto crc8_sensirion_data = std::array{std::byte{0xBE}, std::byte{0xEF}};
static_assert(Crc8<crc8::Nrsc5>::calculate(crc8_sensirion_data) == std::byte{0x92});

} // namespace detail

} // namespace ptl
