/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/i2c/devices/sht45.hpp"
#include "picocpp/gpio.hpp"
#include "picocpp/i2c/controller.hpp"

#include <pico/stdlib.h>

// #include "pico/cyw43_arch.h"

constexpr auto TIME_MEASURE_MS = 20;
constexpr auto TIME_DELAY_MS = 1000;

using i2c0_pins = picocpp::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;
using led_group_0 = picocpp::GpioGroup<6, 8>;
using led_group_1 = picocpp::GpioGroup<7, 9>;

auto temp_i2c = picocpp::i2c::controller_0;

void init_pins()
{
   i2c0_pins::set_function(picocpp::GpioFunction::i2c);

   led_group_0::init();
   led_group_0::set_direction_output();
   led_group_0::output_low();

   led_group_1::init();
   led_group_1::set_direction_output();
   led_group_1::output_high();

   // cyw43_arch_init();
   // cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);
}

int main()
{
   stdio_init_all();
   init_pins();

   temp_i2c.init(picocpp::i2c::BaudRate::fast);
   picocpp::i2c::sht45 sht45{temp_i2c};

   while (true)
   {
      sht45.measure();
      sleep_ms(TIME_MEASURE_MS);

      if (auto measurement = sht45.read())
      {
         const auto [temp, rh] = measurement.value();
         printf("Temp: %f, RH: %f \n", temp * 9.0 / 5.0 + 32.0, rh);
      }
      else
      {
         printf("Could not read from SHT45 \n");
      }
      sleep_ms(TIME_DELAY_MS);

      led_group_0::toggle_output();
      led_group_1::toggle_output();

      auto x = led_group_0::read_output();
      auto pins = led_group_0::indices();

      printf("LED_GROUP_A output: %i, %i \n", x[0], x[1]);
      printf("LED_GROUP_A pins: %i, %i \n", pins[0], pins[1]);
   }
}
