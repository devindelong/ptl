/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <cstdint>
#include <type_traits>
#include <utility>

namespace picocpp
{
// Needs to go somewhere else.
#define PICOCPP_TIME_CRITICAL_SECTION(cls, name)              \
   [[gnu::section(".time_critical.picocpp_" #cls "_" #name)]]

namespace detail
{
// +0x0000   normal    reg = value
// +0x1000   xor       reg = reg ^ value
// +0x2000   set       reg = reg | value
// +0x3000   clear     reg = reg & ~value
enum class RegisterAlias : std::uint32_t
{
   normal = 0x0,
   atomic_bitwise_xor = 0x1,
   atomic_bitwise_set = 0x2,
   atomic_bitwise_clear = 0x3,
};

inline constexpr auto register_alias_shift = std::uint32_t{12};

// Pure address arithmetic -- the one genuinely compile-time piece.
[[nodiscard]] constexpr auto register_alias_offset(RegisterAlias alias) noexcept -> std::uint32_t
{
   return std::to_underlying(alias) << register_alias_shift;
}

static_assert(register_alias_offset(RegisterAlias::normal) == 0x0000u);
static_assert(register_alias_offset(RegisterAlias::atomic_bitwise_xor) == 0x1000u);
static_assert(register_alias_offset(RegisterAlias::atomic_bitwise_set) == 0x2000u);
static_assert(register_alias_offset(RegisterAlias::atomic_bitwise_clear) == 0x3000u);

template <typename T>
[[nodiscard]] auto register_alias_ptr(volatile T& reg, RegisterAlias alias) noexcept -> volatile T*
{
   auto base = reinterpret_cast<std::uintptr_t>(&reg);
   return reinterpret_cast<volatile T*>(base + register_alias_offset(alias));
}
} // namespace detail

template <typename T>
auto atomic_register_xor(volatile T& reg, std::type_identity_t<T> mask) noexcept -> void
{
   *register_alias_ptr(reg, detail::RegisterAlias::atomic_bitwise_xor) = mask;
}

template <typename T>
auto atomic_register_set(volatile T& reg, std::type_identity_t<T> mask) noexcept -> void
{
   *register_alias_ptr(reg, detail::RegisterAlias::atomic_bitwise_set) = mask;
}

template <typename T>
auto atomic_register_clear(volatile T& reg, std::type_identity_t<T> mask) noexcept -> void
{
   *register_alias_ptr(reg, detail::RegisterAlias::atomic_bitwise_clear) = mask;
}

template <typename T>
auto write_register_masked(
   volatile T& reg, std::type_identity_t<T> value, std::type_identity_t<T> mask) noexcept -> void
{
   atomic_register_xor(reg, static_cast<T>((reg ^ value) & mask));
}

} // namespace picocpp
