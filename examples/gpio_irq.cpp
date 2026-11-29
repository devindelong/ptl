/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

// GPIO interrupt example.
//
// First runs a self-test that forces an interrupt on the button pin, so the dispatcher can be
// checked without any wiring. Then counts presses of a button wired from GPIO 14 to ground.
//
// The callbacks are placed in RAM with PTL_TIME_CRITICAL_SECTION, like ptl's interrupt handler,
// so an interrupt never waits on a flash (XIP) cache miss. The handler calls them through a
// function pointer, so they cannot be inlined back into flash code.

#include "ptl/gpio/gpio.hpp"
#include "ptl/irq.hpp"
#include "ptl/sections.hpp"

#include <pico/stdlib.h>

#include <cstdio>

namespace
{
using button = ptl::Gpio14;
using event = ptl::GpioIrqEvent;

volatile unsigned forced_calls = 0;
volatile unsigned button_presses = 0;

PTL_TIME_CRITICAL_SECTION(gpio_irq_example, on_forced)
void on_forced(std::size_t, event, void*)
{
   // Forced events cannot be acknowledged, so stop forcing or this fires again on return.
   button::unforce_irq();
   forced_calls = forced_calls + 1;
}

PTL_TIME_CRITICAL_SECTION(gpio_irq_example, on_button)
void on_button(std::size_t, event events, void*)
{
   if (ptl::has_any(events, event::edge_fall))
   {
      button_presses = button_presses + 1;
   }
}
} // namespace

int main()
{
   stdio_init_all();
   sleep_ms(2000); // Give USB serial time to connect.

   button::init();
   button::set_pull(ptl::GpioPull::up);

   // All bank 0 GPIOs share one interrupt line, so this sets the priority of every GPIO
   // callback, not only the button's. High lets them preempt USB stdio's interrupts (normal).
   ptl::Irq<ptl::gpio_bank0_irq>::set_priority(ptl::IrqPriority::high);

   // Self-test: the callback should run exactly once.
   button::set_irq_callback(on_forced);
   button::force_irq(event::edge_rise);
   sleep_ms(10);
   std::printf(
      "forced interrupt self-test: %s (%u call(s))\n", forced_calls == 1 ? "pass" : "FAIL",
      forced_calls);

   // Button: count falling edges (the pin is pulled up, so a press pulls it low).
   button::set_irq_callback(on_button);
   button::enable_irq(event::edge_fall);

   auto reported = 0u;
   while (true)
   {
      if (const auto presses = button_presses; presses != reported)
      {
         reported = presses;
         std::printf("button presses: %u\n", presses);
      }
      sleep_ms(10);
   }
}
