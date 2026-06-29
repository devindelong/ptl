/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include <hardware/clocks.h>
#include <hardware/gpio.h>
#include <hardware/i2c.h>
#include <pico/error.h>
#include <pico/stdlib.h>

#include "picocpp/Gpio.hpp"
#include "picocpp/i2c/controller.hpp"
#include "picocpp/i2c/devices/sht45.hpp"

constexpr auto TIME_ON = 100;
constexpr auto TIME_OFF_SHORT = 250;
constexpr auto TIME_OFF_LONG = 550;

constinit auto HEARTBEAT_LED_PIN = picocpp::Gpio{PICO_DEFAULT_LED_PIN};

constexpr auto I2C_NUM = PICO_DEFAULT_I2C;
constinit auto I2C_SDA_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SDA_PIN};
constinit auto I2C_SCL_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SCL_PIN};

auto& temp_i2c = picocpp::i2c::controller_0;

void init_pins()
{
   // Heartbeat LED.
   HEARTBEAT_LED_PIN.init();
   HEARTBEAT_LED_PIN.set_direction(picocpp::GpioDirection::Out);

   // Temp i2c.
   I2C_SDA_PIN.set_function(picocpp::GpioFunction::I2C);
   I2C_SCL_PIN.set_function(picocpp::GpioFunction::I2C);
}

int main()
{
   stdio_init_all();
   init_pins();

   temp_i2c.init(picocpp::i2c::baud_rate::fast);
   picocpp::i2c::sht45 sht45{temp_i2c};

   while (true)
   {
      sht45.measure();
      HEARTBEAT_LED_PIN.set_output_low();
      sleep_ms(TIME_OFF_SHORT);

      HEARTBEAT_LED_PIN.set_output_high();
      sleep_ms(TIME_ON);

      HEARTBEAT_LED_PIN.set_output_low();
      sleep_ms(TIME_OFF_LONG);

      HEARTBEAT_LED_PIN.set_output_high();
      sleep_ms(TIME_ON);

      if (auto measurement = sht45.read())
      {
         const auto [temp, rh] = measurement.value();
         printf("Temp: %f, RH: %f \n", temp * 9.0 / 5.0 + 32.0, rh);
      }
      else
      {
         printf("Could not read from SHT45 \n");
      }
   }
}
