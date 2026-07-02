/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <pico/time.h>

#include <chrono>
#include <concepts>
#include <type_traits>

namespace picocpp::chrono
{
namespace detail
{

/**
 * @brief Concept to check if a type is std::chrono::time_point.
 * @detail Private implementation where this fails if T is cvref qualified.
 */
template <typename T>
concept chrono_time_point_impl = requires {
   typename T::clock;
   typename T::duration;
   typename T::rep;
   typename T::period;
   requires std::same_as<T, std::chrono::time_point<typename T::clock, typename T::duration>>;
};

/**
 * @brief Concept to check if a type is std::chrono::duration.
 * @detail Private implementation where this fails if T is cvref qualified.
 */
template <typename T>
concept chrono_duration_impl = requires {
   typename T::rep;
   typename T::period;
   requires std::same_as<T, std::chrono::duration<typename T::rep, typename T::period>>;
};
} // namespace detail

/**
 * @brief Concept to check if a type is std::chrono::time_point.
 * @tparam T Possibly cvref qualified type to check.
 */
template <typename T>
concept chrono_time_point = detail::chrono_time_point_impl<std::remove_cvref_t<T>>;

/**
 * @brief Concept to check if a type is std::chrono::duration.
 * @tparam T Possibly cvref qualified type to check.
 */
template <typename T>
concept chrono_duration = detail::chrono_duration_impl<std::remove_cvref_t<T>>;

struct absolute_clock
{
   using rep = uint64_t;
   using period = std::micro;
   using duration = std::chrono::duration<rep, period>;
   using time_point = std::chrono::time_point<absolute_clock>;

   static constexpr bool is_steady = true;

   static time_point now() noexcept { return time_point{duration{time_us_64()}}; }

   // Convert to Pico SDK absolute_time_t
   static absolute_time_t to_absolute_time_t(time_point tp) noexcept
   {
      return from_us_since_boot(tp.time_since_epoch().count());
   }

   // Convert from Pico SDK absolute_time_t
   static time_point from_absolute_time_t(absolute_time_t t) noexcept
   {
      return time_point{duration{to_us_since_boot(t)}};
   }
};

} // namespace picocpp::chrono
