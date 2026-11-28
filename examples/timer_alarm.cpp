/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/timer.hpp"

#include <pico/stdlib.h>

#include <cstdint>
#include <cstdio>

// Uses alarm 0 to time a 500 ms wait by polling the alarm's flag, and checks it against the
// counter. Output goes to USB stdio. On RP2350 it uses TIMER1, which the SDK leaves alone. The
// RP2040 has only one timer, so there it uses TIMER0; the SDK's alarm pool uses alarm 3 of it,
// so alarm 0 is still free.

constexpr auto ALARM_TICKS = std::uint32_t{500'000}; // 500 ms at 1 MHz

#if PICO_RP2350
using Timer = ptl::Timer<1>;
#else
using Timer = ptl::Timer<0>;
#endif
constexpr auto Alarm = std::size_t{0};

int main()
{
   stdio_init_all();

   Timer::clear_alarm<Alarm>();

   while (true)
   {
      const auto start = Timer::now();

      if (not Timer::set_alarm_after<Alarm>(ALARM_TICKS))
      {
         std::printf("Alarm target passed before it was armed\n");
         continue;
      }

      while (not Timer::alarm_fired<Alarm>())
      {
      }
      Timer::clear_alarm<Alarm>();

      const auto elapsed = Timer::now() - start;
      std::printf(
         "Alarm fired after %llu us (asked for %lu us), IRQ %lu\n",
         static_cast<unsigned long long>(elapsed), static_cast<unsigned long>(ALARM_TICKS),
         static_cast<unsigned long>(Timer::alarm_irq<Alarm>));
   }
}
