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

#   include "ptl/irq.hpp"
#   include "ptl/timer.hpp"
#   include "ptl/trng.hpp"

#   include <cstdint>

// Makes random blocks with the TRNG's interrupt instead of the blocking read(). main() starts a
// run; the handler takes the block when block_ready fires, and restarts the run if a health test
// throws it away. Output goes to USB stdio.

using Trng = ptl::Trng;
using TrngIrq = ptl::Irq<Trng::irq>;

constexpr auto BLOCK_TIMEOUT_US = 500'000;
constexpr auto TIME_DELAY_MS = 1000;

namespace
{
// Written by the handler, read by main().
Trng::Block block{};
volatile auto block_ready = false;
volatile auto handler_calls = 0u;
volatile auto retries = 0u;
volatile auto resets = 0u;

[[nodiscard]] constexpr auto has(ptl::TrngInterrupt sources, ptl::TrngInterrupt source) -> bool
{
   return (sources & source) != ptl::TrngInterrupt::none;
}

void on_trng()
{
   handler_calls = handler_calls + 1;
   const auto pending = Trng::pending_interrupts();

   if (has(pending, ptl::TrngInterrupt::autocorrelation))
   {
      // The TRNG has stopped; only a reset clears this. reset() keeps the interrupt enables.
      resets = resets + 1;
      Trng::reset();
      Trng::start();
   }
   else if (has(pending, ptl::TrngInterrupt::block_ready))
   {
      // take_block() also stops the source, so nothing more is raised until the next start().
      block = Trng::take_block();
      block_ready = true;
   }
   else if (has(pending, ptl::TrngInterrupt::repetition | ptl::TrngInterrupt::von_neumann))
   {
      // The run was thrown away. start() clears these and tries again.
      retries = retries + 1;
      Trng::start();
   }
}
} // namespace

int main()
{
   stdio_init_all();

   Trng::init();
   TrngIrq::set_handler(on_trng);
   TrngIrq::enable();
   Trng::enable_interrupts(ptl::TrngInterrupt::all);

   while (true)
   {
      block_ready = false;
      handler_calls = 0;
      retries = 0;
      resets = 0;

      const auto start = ptl::Timer0::now();
      Trng::start();
      while (not block_ready and ptl::Timer0::now() - start < BLOCK_TIMEOUT_US)
      {
      }
      const auto elapsed = ptl::Timer0::now() - start;

      if (block_ready)
      {
         std::printf("Random block (%llu us):", static_cast<unsigned long long>(elapsed));
         for (const auto word : block)
         {
            std::printf(" %08lx", static_cast<unsigned long>(word));
         }
         std::printf(
            "  [%u handler call(s), %u retry(s), %u reset(s)]\n", handler_calls, retries, resets);
      }
      else
      {
         std::printf("TRNG timed out after %u handler call(s)\n", handler_calls);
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
