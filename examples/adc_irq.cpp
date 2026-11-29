/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/adc.hpp"
#include "ptl/irq.hpp"

#include <pico/stdlib.h>

#include <cstdint>
#include <cstdio>

// Samples the on-chip temperature sensor continuously and collects the samples with the FIFO
// interrupt, so no wiring is needed. The ADC runs free at 1 kHz; the interrupt fires once the
// FIFO holds 4 samples, and the handler empties it. Once a second, main() prints how many samples
// arrived and their average temperature. Output goes to USB stdio.

using Adc = ptl::Adc;
using AdcIrq = ptl::Irq<Adc::irq>;

constexpr auto SAMPLE_RATE_HZ = std::uint32_t{1000};
constexpr auto FIFO_THRESHOLD = std::uint8_t{4};
constexpr auto REPORT_PERIOD_MS = 1000;

namespace
{
// Written by the handler, read and reset by main() with the interrupt disabled.
volatile auto sample_count = 0u;
volatile auto sample_sum = std::uint32_t{0};
volatile auto handler_calls = 0u;
volatile auto errors = 0u;

void on_adc()
{
   handler_calls = handler_calls + 1;

   // Reading the FIFO below the threshold clears the interrupt.
   while (not Adc::fifo_empty())
   {
      if (const auto sample = Adc::read_fifo())
      {
         sample_sum = sample_sum + *sample;
         sample_count = sample_count + 1;
      }
      else
      {
         errors = errors + 1;
      }
   }
}
} // namespace

int main()
{
   stdio_init_all();

   Adc::init();
   Adc::enable_temperature_sensor();
   Adc::select_input(Adc::temperature_input);
   const auto rate = Adc::set_sample_rate(SAMPLE_RATE_HZ);
   Adc::set_fifo({.threshold = FIFO_THRESHOLD});

   AdcIrq::set_handler(on_adc);
   AdcIrq::enable();
   Adc::enable_fifo_interrupt();
   Adc::start_many();

   while (true)
   {
      sleep_ms(REPORT_PERIOD_MS);

      // Take the totals and start again. The handler cannot run while its line is disabled.
      AdcIrq::disable();
      const auto count = sample_count;
      const auto sum = sample_sum;
      const auto calls = handler_calls;
      const auto error_count = errors;
      sample_count = 0;
      sample_sum = 0;
      handler_calls = 0;
      errors = 0;
      AdcIrq::enable();

      const auto average = count > 0 ? static_cast<std::uint16_t>(sum / count) : std::uint16_t{0};
      std::printf(
         "ADC interrupt: %u samples (rate %lu Hz), %u handler call(s), %u error(s), %.1f C\n",
         count, static_cast<unsigned long>(rate), calls, error_count, Adc::to_celsius(average));
   }
}
