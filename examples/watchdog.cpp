/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/watchdog/watchdog.hpp"

#include <pico/stdlib.h>

#include <chrono>
#include <cstdio>

using Watchdog = ptl::Watchdog;

// The watchdog resets the board if it is not fed for this long.
constexpr auto TIMEOUT = std::chrono::milliseconds{2000};
// How often the loop feeds the watchdog, well inside the timeout.
constexpr auto FEED_INTERVAL_MS = 500;
// How many times to feed it before stopping, so the watchdog resets the board.
constexpr auto FEED_COUNT = 6;
// Time for the USB serial port to reconnect after a reset, so the first lines are not lost.
constexpr auto USB_CONNECT_DELAY_MS = 2000;

// Counts watchdog resets in scratch register 0, which keeps its value through them.
auto& reboot_count = Watchdog::scratch<0>();

[[nodiscard]] auto to_string(ptl::WatchdogReason reason) -> char const*
{
   switch (reason)
   {
   case ptl::WatchdogReason::none:
      return "none";
   case ptl::WatchdogReason::timeout:
      return "timeout";
   case ptl::WatchdogReason::forced:
      return "forced";
   }
   return "unknown";
}

int main()
{
   stdio_init_all();
   sleep_ms(USB_CONNECT_DELAY_MS);

   // A power-on reset clears the scratch registers; anything else that is not ours, such as a
   // bootrom reboot, should start the count again too.
   if (Watchdog::caused_reboot())
   {
      reboot_count = reboot_count + 1;
   }
   else
   {
      reboot_count = 0;
   }

   std::printf("\nWatchdog example\n");
   std::printf("Last reset reason: %s\n", to_string(Watchdog::reason()));
   std::printf("Caused by this program's watchdog: %s\n", Watchdog::caused_reboot() ? "yes" : "no");
   std::printf("Watchdog resets so far: %lu\n", static_cast<unsigned long>(reboot_count));
   std::printf(
      "Max timeout: %lld ms\n",
      static_cast<long long>(
         std::chrono::duration_cast<std::chrono::milliseconds>(Watchdog::max_timeout).count()));

   Watchdog::enable(TIMEOUT);

   for (auto i = 0; i < FEED_COUNT; ++i)
   {
      sleep_ms(FEED_INTERVAL_MS);
      std::printf(
         "Feeding, %lld ms were left\n",
         static_cast<long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(Watchdog::remaining()).count()));
      Watchdog::feed();
   }

   std::printf("No longer feeding; the watchdog will reset the board\n");
   while (true)
   {
      std::printf(
         "  %lld ms left\n",
         static_cast<long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(Watchdog::remaining()).count()));
      sleep_ms(FEED_INTERVAL_MS);
   }
}
