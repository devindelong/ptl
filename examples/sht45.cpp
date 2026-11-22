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

#include <cstdio>

// #include "pico/cyw43_arch.h"

constexpr auto TIME_MEASURE_MS = 20;
// The SHT45 datasheet gives a maximum soft reset time of 1ms.
constexpr auto TIME_RESET_MS = 1;
constexpr auto TIME_DELAY_MS = 1000;

using I2cPins = ptl::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;
using I2c = ptl::I2c<PICO_DEFAULT_I2C>;
using Sht45 = ptl::devices::i2c::Sht45<I2c>;

int main()
{
   stdio_init_all();
   I2cPins::set_function(ptl::GpioFunction::i2c);

   if (not I2c::init(ptl::I2cSpeed::fast))
   {
      while (true)
      {
         std::printf("I2C init failed \n");
         sleep_ms(TIME_DELAY_MS);
      }
   }

   auto sht45 = Sht45{};

   // Start the sensor from a known state.
   if (auto reset = sht45.reset(); not reset)
   {
      std::printf("SHT45 reset failed: %s\n", ptl::to_string(reset.error().code).data());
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
         std::printf("Temp: %f, RH: %f \n", temp * 9.0 / 5.0 + 32.0, rh);
      }
      else
      {
         std::printf("Could not read from SHT45: %s\n", ptl::to_string(measurement.error().code).data());
      }

      sleep_ms(TIME_DELAY_MS);
   }
}
