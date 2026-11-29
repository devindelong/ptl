/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/gpio/gpio.hpp"
#include "ptl/irq.hpp"
#include "ptl/timer.hpp"

#include <pico/platform/common.h>
#include <pico/stdlib.h>

#include <array>
#include <cstdint>
// #include <tuple>

// Blinks an LED on GPIO 9 from a periodic timer alarm, entirely in the background. main() arms
// alarm 0 of TIMER0 once; after that the interrupt handler toggles the LED and re-arms the alarm
// one period after its last target, so the LED is on for 500 ms and off for 500 ms without
// drifting, however late the handler runs. The SDK's alarm pool uses alarm 3 of TIMER0, so
// alarm 0 is free on both RP2040 and RP2350.
constexpr auto delays = std::array{100'000uz, 250'000uz, 100'000uz, 550'000uz};
auto delay_index = std::size_t{0};

using Led = ptl::Gpio9;
using Timer = ptl::Timer0;
constexpr auto Alarm = std::size_t{0};
using AlarmIrq = ptl::Irq<Timer::alarm_irq<Alarm>>;

namespace
{
// Runs when the alarm fires. Clearing the alarm acknowledges the interrupt; otherwise the handler
// would run again as soon as it returned.
void on_alarm()
{
   // One period after the alarm that just fired, however late this handler runs. set_alarm()
   // only fails if that target has already passed, which needs the handler to run a whole period
   // late.
   const auto next = Timer::alarm_target<Alarm>() + delays[delay_index % delays.size()];
   Timer::clear_alarm<Alarm>();
   std::ignore = Timer::set_alarm<Alarm>(next);
   Led::toggle_output();
   ++delay_index;
}
} // namespace

int main()
{
   // Nothing is printed, but this starts USB, which `picotool load -f` uses to reboot the board
   // into BOOTSEL for the next flash. Without it, the board has to be put in BOOTSEL by hand.
   stdio_init_all();

   Led::init();
   Led::set_direction_output();

   Timer::clear_alarm<Alarm>();
   AlarmIrq::set_handler(on_alarm);
   AlarmIrq::enable();
   Timer::enable_alarm_interrupt<Alarm>();

   // Arm the alarm once. From here on the handler keeps it going.
   std::ignore = Timer::set_alarm_after<Alarm>(delays[0]);

   // Nothing left to do here; the LED blinks from the interrupt.
   while (true)
   {
      tight_loop_contents();
   }
}
