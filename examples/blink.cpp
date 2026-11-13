/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/gpio/gpio.hpp"

#include <pico/stdlib.h>

#include <cstdio>

constexpr auto TIME_ON = 100;
constexpr auto TIME_OFF_SHORT = 250;
constexpr auto TIME_OFF_LONG = 550;

int main()
{
   stdio_init_all();

#ifdef PICO_DEFAULT_LED_PIN
   using led = ptl::Gpio<PICO_DEFAULT_LED_PIN>;

   led::init();
   led::set_direction_output();

   while (true)
   {
      led::output_high();
      sleep_ms(TIME_ON);

      led::output_low();
      sleep_ms(TIME_OFF_SHORT);

      led::output_high();
      sleep_ms(TIME_ON);

      led::output_low();
      sleep_ms(TIME_OFF_LONG);
   }
#else
   std::printf("Cannot run blink program. \n");
   std::printf("PICO_DEFAULT_LED_PIN is not defined! \n");
#endif // PICO_DEFAULT_LED_PIN
}
