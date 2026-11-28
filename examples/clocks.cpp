/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/clocks.hpp"

#include <hardware/clocks.h>
#include <pico/stdlib.h>

#include <array>
#include <cstdio>
#include <utility>

// Prints each clock's frequency as ptl::Clocks reads it from the registers, next to the value
// the SDK recorded when it configured the clock, every few seconds over USB stdio.

constexpr auto TIME_DELAY_MS = 3000;

int main()
{
   stdio_init_all();

   constexpr auto clocks = std::to_array<std::pair<ptl::ClockGenerator, const char*>>({
      {ptl::ClockGenerator::ref, "clk_ref"},
      {ptl::ClockGenerator::sys, "clk_sys"},
      {ptl::ClockGenerator::peri, "clk_peri"},
      {ptl::ClockGenerator::usb, "clk_usb"},
      {ptl::ClockGenerator::adc, "clk_adc"},
#if PICO_RP2040
      {ptl::ClockGenerator::rtc, "clk_rtc"},
#else
      {ptl::ClockGenerator::hstx, "clk_hstx"},
#endif
   });

   while (true)
   {
      std::printf("%-9s %12s %12s\n", "clock", "ptl (Hz)", "SDK (Hz)");
      for (const auto& [clock, name] : clocks)
      {
         const auto sdk_hz = clock_get_hz(static_cast<clock_handle_t>(clock));
         if (const auto hz = ptl::Clocks::frequency(clock))
         {
            std::printf(
               "%-9s %12lu %12lu%s\n", name, static_cast<unsigned long>(*hz),
               static_cast<unsigned long>(sdk_hz), *hz == sdk_hz ? "" : "  MISMATCH");
         }
         else
         {
            std::printf("%-9s %12s %12lu\n", name, "unknown", static_cast<unsigned long>(sdk_hz));
         }
      }
      std::printf("\n");
      sleep_ms(TIME_DELAY_MS);
   }
}
