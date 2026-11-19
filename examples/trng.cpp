/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include <pico/stdlib.h>

#include <cstdio>

#if PICO_RP2350

#include "ptl/trng.hpp"

#include <chrono>

using Trng = ptl::Trng;

// How long to wait for one block. Most take about 2.3 ms with the default settings, but an
// occasional one takes 100 times longer.
constexpr auto READ_TIMEOUT = std::chrono::milliseconds{500};
constexpr auto TIME_DELAY_MS = 1000;

[[nodiscard]] auto to_string(ptl::TrngError error) -> char const*
{
   switch (error)
   {
   case ptl::TrngError::timeout:
      return "timeout";
   case ptl::TrngError::autocorrelation:
      return "autocorrelation";
   }
   return "unknown";
}

int main()
{
   stdio_init_all();

   Trng::init();

   while (true)
   {
      const auto start = ptl::chrono::AbsoluteClock::now();
      const auto block = Trng::read_for(READ_TIMEOUT);
      const auto elapsed = ptl::chrono::AbsoluteClock::now() - start;

      if (block)
      {
         std::printf("Random block (%lld us):", static_cast<long long>(elapsed.count()));
         for (const auto word : *block)
         {
            std::printf(" %08lx", static_cast<unsigned long>(word));
         }
         std::printf("\n");
      }
      else
      {
         std::printf("TRNG read failed: %s\n", to_string(block.error()));
      }

      sleep_ms(TIME_DELAY_MS);
   }
}

#else

int main()
{
   stdio_init_all();

   while (true)
   {
      std::printf("The TRNG is only available on RP2350\n");
      sleep_ms(1000);
   }
}

#endif
