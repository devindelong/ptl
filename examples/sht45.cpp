/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/devices/i2c/sht45.hpp"
#include "ptl/gpio/gpio_function.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/i2c/i2c.hpp"

#include <pico/stdlib.h>

// #include "pico/cyw43_arch.h"

constexpr auto TIME_MEASURE_MS = 20;
// The SHT45 datasheet gives a maximum soft reset time of 1ms.
constexpr auto TIME_RESET_MS = 1;
constexpr auto TIME_DELAY_MS = 1000;

using I2cPins = ptl::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;
using LedGroup0 = ptl::GpioGroup<6, 8>;
using LedGroup1 = ptl::GpioGroup<7, 9>;

using I2c = ptl::I2c<PICO_DEFAULT_I2C>;
using Sht45 = ptl::devices::i2c::Sht45<I2c>;

void init_pins()
{
   I2cPins::set_function(ptl::GpioFunction::i2c);

   LedGroup0::init();
   LedGroup0::set_direction_output();
   LedGroup0::output_low();

   LedGroup1::init();
   LedGroup1::set_direction_output();
   LedGroup1::output_high();

   // cyw43_arch_init();
   // cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);
}

int main()
{
   stdio_init_all();
   init_pins();

   if (not I2c::init(ptl::I2cSpeed::fast))
   {
      while (true)
      {
         printf("I2C init failed \n");
         sleep_ms(TIME_DELAY_MS);
      }
   }

   auto sht45 = Sht45{};

   // Start the sensor from a known state.
   if (auto reset = sht45.reset(); not reset)
   {
      printf("SHT45 reset failed: %s\n", ptl::to_string(reset.error().code).data());
   }
   sleep_ms(TIME_RESET_MS);

   while (true)
   {
      auto measurement = sht45.measure().and_then(
         [&]
         {
            sleep_ms(TIME_MEASURE_MS);
            return sht45.read();
         });

      if (measurement)
      {
         const auto [temp, rh] = measurement.value();
         printf("Temp: %f, RH: %f \n", temp * 9.0 / 5.0 + 32.0, rh);
      }
      else
      {
         printf("Could not read from SHT45: %s\n", ptl::to_string(measurement.error().code).data());
      }
      sleep_ms(TIME_DELAY_MS);

      LedGroup0::toggle_output();
      LedGroup1::toggle_output();

      auto x = LedGroup0::read_output();
      auto pins = LedGroup0::indices();

      printf("LED_GROUP_A output: %i, %i \n", x[0], x[1]);
      printf("LED_GROUP_A pins: %i, %i \n", pins[0], pins[1]);
   }
}
