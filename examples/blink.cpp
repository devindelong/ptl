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

constexpr auto LED_PIN = PICO_DEFAULT_LED_PIN;
constexpr auto TX_PIN = 22;

int main()
{

   stdio_init_all();

#ifndef PICO_DEFAULT_LED_PIN
#   warning blink example requires a board with a regular LED
#else

   gpio_init(LED_PIN);
   gpio_set_dir(LED_PIN, GPIO_OUT);
   gpio_init(TX_PIN);
   gpio_set_dir(TX_PIN, GPIO_OUT);

   while (true)
   {
      gpio_put(LED_PIN, 1);
      gpio_put(TX_PIN, 1);
      sleep_ms(TIME_ON);

      gpio_put(LED_PIN, 0);
      gpio_put(TX_PIN, 0);
      sleep_ms(TIME_OFF_SHORT);

      gpio_put(LED_PIN, 1);
      gpio_put(TX_PIN, 1);
      sleep_ms(TIME_ON);

      gpio_put(LED_PIN, 0);
      gpio_put(TX_PIN, 0);
      sleep_ms(TIME_OFF_LONG);

      printf("Hello World! \n");
   }
#endif
}
