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

constexpr auto TIME_ON = 100;
constexpr auto TIME_OFF_SHORT = 250;
constexpr auto TIME_OFF_LONG = 550;

int main()
{
   stdio_init_all();

#ifdef PICO_DEFAULT_LED_PIN
   gpio_init(PICO_DEFAULT_LED_PIN);
   gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

   while (true)
   {
      gpio_put(PICO_DEFAULT_LED_PIN, 1);
      sleep_ms(TIME_OFF_SHORT);

      gpio_put(PICO_DEFAULT_LED_PIN, 0);
      sleep_ms(TIME_OFF_SHORT);

      gpio_put(PICO_DEFAULT_LED_PIN, 1);
      sleep_ms(TIME_OFF_SHORT);

      gpio_put(PICO_DEFAULT_LED_PIN, 0);
   }
#else
   printf("Cannot run blink program. \n");
   printf("PICO_DEFAULT_LED_PIN is not defined! \n");
#endif // PICO_DEFAULT_LED_PIN
}
