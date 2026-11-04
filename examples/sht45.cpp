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
#include "picocpp/gpio/gpio_function.hpp"
#include "picocpp/i2c/controller.hpp"

#include <pico/stdlib.h>

// #include "pico/cyw43_arch.h"
#include "picocpp/gpio/gpio.hpp"
#include "picocpp/gpio/gpio_group.hpp"
#include "picocpp/register/atomic.hpp"

constexpr auto TIME_MEASURE_MS = 20;
constexpr auto TIME_DELAY_MS = 1000;

constexpr auto I2C_NUM = PICO_DEFAULT_I2C;
constinit auto I2C_SDA_PIN = picocpp::Gpio<PICO_DEFAULT_I2C_SDA_PIN>{};
constinit auto I2C_SCL_PIN = picocpp::Gpio<PICO_DEFAULT_I2C_SCL_PIN>{};

constinit auto LED_GROUP_A = picocpp::GpioGroup<6, 8>{};
constinit auto LED_GROUP_B = picocpp::GpioGroup<7, 9>{};

auto temp_i2c = picocpp::i2c::controller_0;

void init_pins()
{
   I2C_SDA_PIN.set_function(picocpp::gpio_function::i2c);
   I2C_SCL_PIN.set_function(picocpp::gpio_function::i2c);

   LED_GROUP_A.init();
   LED_GROUP_A.set_direction_output();
   LED_GROUP_A.output_low();

   LED_GROUP_B.init();
   LED_GROUP_B.set_direction_output();
   LED_GROUP_B.output_high();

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

      LED_GROUP_A.toggle_output();
      LED_GROUP_B.toggle_output();
      auto x = LED_GROUP_A.read_output();
      auto pins = LED_GROUP_A.indices();
      printf("LED_GROUP_A output: %i, %i \n", x[0], x[1]);
      printf("LED_GROUP_A pins: %i, %i \n", pins[0], pins[1]);
   }
}
