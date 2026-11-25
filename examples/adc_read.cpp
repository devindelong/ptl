/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/adc.hpp"
#include "ptl/functional.hpp"
#include "ptl/system.hpp"

#include <pico/stdlib.h>

#include <cstdint>
#include <cstdio>

// Reads the on-chip temperature sensor and the first ADC pin once a second, then takes a burst
// of free-running samples from the pin through the FIFO. Output goes to USB stdio. The pin
// floats unless something is connected, so its readings will wander.

constexpr auto TIME_DELAY_MS = 1000;
constexpr auto BURST_RATE_HZ = std::uint32_t{10'000};
constexpr auto BURST_SAMPLES = 8;

using Adc = ptl::Adc;

constexpr auto AdcPin = ptl::system::adc_base_pin;

int main()
{
   stdio_init_all();

   Adc::init();
   Adc::init_input<AdcPin>();
   Adc::enable_temperature_sensor();

   const auto rate = Adc::set_sample_rate(BURST_RATE_HZ);

   while (true)
   {
      if (auto temperature = Adc::read_temperature())
      {
         std::printf("Temperature: %.1f C\n", *temperature);
      }
      else
      {
         std::printf("Temperature conversion failed\n");
      }

      if (auto sample = Adc::read(Adc::input_of<AdcPin>))
      {
         std::printf("GPIO %u: %u (%.3f V)\n", AdcPin, *sample, Adc::to_volts(*sample));
      }
      else
      {
         std::printf("GPIO %u conversion failed\n", AdcPin);
      }

      // Free-running burst through the FIFO.
      Adc::clear_fifo();
      Adc::clear_fifo_flags();
      Adc::set_fifo({.threshold = 1});
      Adc::start_many();

      std::printf("Burst at %lu Hz:", static_cast<unsigned long>(rate));

      ptl::repeat(
         []
         {
            Adc::read_fifo()
               .and_then(
                  [](auto sample) -> Adc::Expected<std::uint16_t>
                  {
                     std::printf(" %u", sample);
                     return sample;
                  })
               .or_else(
                  [](auto err) -> Adc::Expected<std::uint16_t>
                  {
                     std::printf(" err");
                     return std::unexpected{err};
                  });
         },
         BURST_SAMPLES);
      std::printf("\n");

      Adc::stop_many();
      Adc::wait_ready();
      Adc::disable_fifo();
      if (Adc::fifo_overflowed())
      {
         std::printf("FIFO overflowed during the burst\n");
      }

      sleep_ms(TIME_DELAY_MS);
   }
}
