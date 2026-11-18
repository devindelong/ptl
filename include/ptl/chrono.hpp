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
#include <cstdint>
#include <type_traits>

namespace ptl::chrono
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

/**
 * @brief Clock that counts microseconds since boot, read from the Pico SDK's system timer.
 *
 * Meets the standard Clock requirements, so its time points and durations work with
 * std::chrono. The representation is signed, so subtracting a later time point from an earlier
 * one gives a negative duration, as it does for the standard clocks.
 */
struct AbsoluteClock
{
   using rep = std::int64_t;                                   ///< Tick count type.
   using period = std::micro;                                  ///< One tick is one microsecond.
   using duration = std::chrono::duration<rep, period>;        ///< Duration in ticks.
   using time_point = std::chrono::time_point<AbsoluteClock>;  ///< Time since boot.

   /// The clock never goes backwards.
   static constexpr bool is_steady = true;

   /**
    * @brief Gets the current time.
    * @return The time since boot.
    */
   [[nodiscard]] static auto now() noexcept -> time_point
   {
      return time_point{duration{static_cast<rep>(time_us_64())}};
   }

   /**
    * @brief Converts a time point to the Pico SDK's absolute_time_t.
    * @param tp The time point. Must not be before boot.
    * @return The same time as an absolute_time_t.
    */
   [[nodiscard]] static auto to_absolute_time_t(time_point tp) noexcept -> absolute_time_t
   {
      return from_us_since_boot(static_cast<std::uint64_t>(tp.time_since_epoch().count()));
   }

   /**
    * @brief Converts a Pico SDK absolute_time_t to a time point.
    * @param t The absolute time.
    * @return The same time as a time point.
    */
   [[nodiscard]] static auto from_absolute_time_t(absolute_time_t t) noexcept -> time_point
   {
      return time_point{duration{static_cast<rep>(to_us_since_boot(t))}};
   }
};

static_assert(std::chrono::is_clock_v<AbsoluteClock>);

} // namespace ptl::chrono
