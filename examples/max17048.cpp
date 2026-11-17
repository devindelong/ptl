/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/devices/i2c/max17048.hpp"
#include "ptl/gpio.hpp"
#include "ptl/gpio/gpio_function.hpp"
#include "ptl/i2c/i2c_controller.hpp"

#include <pico/stdlib.h>

constexpr auto TIME_DELAY_MS = 1000;

using I2c = ptl::I2cController<PICO_DEFAULT_I2C>;
using Max17048 = ptl::devices::i2c::Max17048<I2c>;

constinit auto I2C_SDA_PIN = ptl::Gpio<PICO_DEFAULT_I2C_SDA_PIN>{};
constinit auto I2C_SCL_PIN = ptl::Gpio<PICO_DEFAULT_I2C_SCL_PIN>{};

void init_pins()
{
   I2C_SDA_PIN.set_function(ptl::GpioFunction::i2c);
   I2C_SCL_PIN.set_function(ptl::GpioFunction::i2c);
}

int main()
{
   stdio_init_all();
   init_pins();

   if (not I2c::init(ptl::I2cMode::fast))
   {
      while (true)
      {
         printf("I2C init failed \n");
         sleep_ms(TIME_DELAY_MS);
      }
   }

   auto battery_monitor = Max17048{};

   while (true)
   {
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

      sleep_ms(TIME_DELAY_MS);
   }
}
