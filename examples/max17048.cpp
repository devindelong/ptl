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
#include "picocpp/i2c/Controller.hpp"
#include "picocpp/i2c/devices/Max17048.hpp"

constexpr auto TIME_ON = 100;
constexpr auto TIME_OFF_SHORT = 250;
constexpr auto TIME_OFF_LONG = 550;

constinit auto HEARTBEAT_LED_PIN = picocpp::Gpio{PICO_DEFAULT_LED_PIN};

constexpr auto I2C_NUM = PICO_DEFAULT_I2C;
constinit auto I2C_SDA_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SDA_PIN};
constinit auto I2C_SCL_PIN = picocpp::Gpio{PICO_DEFAULT_I2C_SCL_PIN};

auto& i2c_bus = picocpp::i2c::controller_1;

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

   i2c_bus.init(picocpp::i2c::BaudRate::fast);
   auto battery_monitor = picocpp::i2c::Max17048{i2c_bus};

   while (true)
   {
      HEARTBEAT_LED_PIN.set_output_low();
      sleep_ms(TIME_OFF_SHORT);

      HEARTBEAT_LED_PIN.set_output_high();
      sleep_ms(TIME_ON);

      HEARTBEAT_LED_PIN.set_output_low();
      sleep_ms(TIME_OFF_LONG);

      HEARTBEAT_LED_PIN.set_output_high();
      sleep_ms(TIME_ON);

      if (auto version = battery_monitor.read_version())
      {
         printf("Version: 0x%02X\n", version.value());
      }
      else
      {
         printf("Could not communicate with device!");
      }

      if (auto charge = battery_monitor.read_precise_charge())
      {
         printf("Battery Percentage: %f\n", charge.value());
      }

      if (auto alerts = battery_monitor.read_alerts())
      {
         printf("Alerts [reset_indicator]: %i\n", alerts->reset_indicator);
         printf("Alerts [voltage_high]: %i\n", alerts->voltage_high);
         printf("Alerts [voltage_low]: %i\n", alerts->voltage_low);
         printf("Alerts [voltage_reset]: %i\n", alerts->voltage_reset);
         printf("Alerts [soc_low]: %i\n", alerts->soc_low);
         printf("Alerts [soc_change]: %i\n", alerts->soc_change);
      }

      if (auto valerts = battery_monitor.read_voltage_alerts())
      {
         printf("VoltageAlerts: min = %i, max = %i \n", valerts->min, valerts->max);
      }

      if (auto id = battery_monitor.read_id())
      {
         printf("ID: %i\n", id.value());
      }

      if (auto vreset = battery_monitor.read_vreset_id())
      {
         printf("VRESET[ID]: %i\n", vreset->id);
         printf("VRESET: %i \n", vreset->voltage_level);
         printf("VRESET[DIS]: %i \n", vreset->disable_analog_comparator);
      }

      if (auto crate = battery_monitor.read_charge_rate())
      {
         printf("CRATE: %f\n", crate.value());
      }
   }
}
