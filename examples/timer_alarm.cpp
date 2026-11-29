/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/irq.hpp"
#include "ptl/timer.hpp"

#include <pico/stdlib.h>

#include <cstdint>
#include <cstdio>

// Uses alarm 0 to time a 500 ms wait, with an interrupt handler that records when the alarm
// fired, and checks it against the counter. It first forces the alarm's interrupt once, to check
// the handler without waiting for the alarm. Output goes to USB stdio. On RP2350 it uses TIMER1,
// which the SDK leaves alone. The RP2040 has only one timer, so there it uses TIMER0; the SDK's
// alarm pool uses alarm 3 of it, so alarm 0 is still free.

constexpr auto ALARM_TICKS = std::uint32_t{500'000}; // 500 ms at 1 MHz

#if PICO_RP2350
using Timer = ptl::Timer1;
#else
using Timer = ptl::Timer0;
#endif
constexpr auto Alarm = std::size_t{0};
using AlarmIrq = ptl::Irq<Timer::alarm_irq<Alarm>>;

namespace
{
// Written by the handler, read by main().
volatile auto alarm_fired = false;
volatile auto handler_calls = 0u;
volatile auto fired_at = std::uint64_t{0};

// Runs when the alarm fires. Clearing the alarm acknowledges the interrupt; otherwise the
// handler would run again as soon as it returned.
void on_alarm()
{
   fired_at = Timer::now();
   Timer::clear_alarm<Alarm>();
   // Only needed for the forced self-test; does nothing otherwise.
   Timer::unforce_alarm_interrupt<Alarm>();
   handler_calls = handler_calls + 1;
   alarm_fired = true;
}
} // namespace

int main()
{
   stdio_init_all();

   Timer::clear_alarm<Alarm>();
   AlarmIrq::set_handler(on_alarm);
   // Above USB stdio's interrupts (normal), so the alarm is timed even while output is sent.
#if PICO_RP2040
   AlarmIrq::set_priority(ptl::IrqPriority::high);
#else
   // RP2350 has 4 steps within each level, and a lower sublevel is more urgent. Sublevel 1 (0x50)
   // is one step less urgent than high itself (0x40), leaving that free for anything more urgent,
   // and still more urgent than normal (0x80).
   AlarmIrq::set_priority(ptl::IrqPriority::high, 1);
#endif
   AlarmIrq::enable();
   Timer::enable_alarm_interrupt<Alarm>();

   // Self-test: forcing the interrupt runs the handler exactly once, though the alarm never fired.
   sleep_ms(2000); // Give USB serial time to connect.
   Timer::force_alarm_interrupt<Alarm>();
   sleep_ms(10);
   std::printf(
      "forced interrupt self-test: %s (%u call(s)), still pending: %d\n",
      handler_calls == 1 ? "pass" : "FAIL", handler_calls, Timer::alarm_interrupt_pending<Alarm>());

   while (true)
   {
      alarm_fired = false;
      const auto start = Timer::now();

      if (not Timer::set_alarm_after<Alarm>(ALARM_TICKS))
      {
         std::printf("Alarm target passed before it was armed\n");
         continue;
      }

      // The handler sets the flag; nothing here touches the timer.
      while (not alarm_fired)
      {
      }

      std::printf(
         "Alarm fired after %llu us (asked for %lu us), IRQ %lu\n",
         static_cast<unsigned long long>(fired_at - start), static_cast<unsigned long>(ALARM_TICKS),
         static_cast<unsigned long>(Timer::alarm_irq<Alarm>));
   }
}
