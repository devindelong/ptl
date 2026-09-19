/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/i2c/devices/Sht45.hpp"
#include "picocpp/Gpio.hpp"
#include "picocpp/i2c/Controller.hpp"

#include <pico/stdlib.h>

constexpr auto TIME_MEASURE_MS = 20;
constexpr auto TIME_DELAY_MS = 1000;

constexpr auto I2C_NUM = PICO_DEFAULT_I2C;
constinit auto I2C_SDA_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SDA_PIN};
constinit auto I2C_SCL_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SCL_PIN};

auto temp_i2c = picocpp::i2c::controller_0;

void init_pins()
{
   I2C_SDA_PIN.set_function(picocpp::GpioFunction::I2C);
   I2C_SCL_PIN.set_function(picocpp::GpioFunction::I2C);
}

static bool state = false;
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
   }
}
