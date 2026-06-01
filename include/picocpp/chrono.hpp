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

namespace picocpp
{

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

using testcl = std::chrono::steady_clock;

} // namespace picocpp
