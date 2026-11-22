/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/devices/i2c/max17048.hpp"
#include "ptl/gpio/gpio_function.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/i2c/i2c.hpp"

#include <pico/stdlib.h>

#include <cstdio>

constexpr auto TIME_DELAY_MS = 1000;

using I2c = ptl::I2c<PICO_DEFAULT_I2C>;
using Max17048 = ptl::devices::i2c::Max17048<I2c>;
using I2cGpios = ptl::GpioGroup<PICO_DEFAULT_I2C_SDA_PIN, PICO_DEFAULT_I2C_SCL_PIN>;

// Prints why a configuration step failed. Returns true if it succeeded.
bool check(char const* step, Max17048::Expected<void> const& result)
{
   if (not result)
   {
      std::printf("%s failed: %s\n", step, ptl::to_string(result.error().code).data());
   }
   return result.has_value();
}

// Sets up the alerts and power modes once at startup. asd
void configure(Max17048& battery_monitor)
{
   // Alert below 3.3V or above 4.2V.
   check("write_voltage_alerts", battery_monitor.write_voltage_alerts({.min = 3300, .max = 4200}));
   // Alert when the charge drops below 10%, and on every 1% change.
   check("write_low_charge_threshold", battery_monitor.write_low_charge_threshold(10));
   check("set_charge_change_alert", battery_monitor.set_charge_change_alert(true));
   // Alert when VCELL drops below the VRESET threshold.
   check("set_voltage_reset_alert", battery_monitor.set_voltage_reset_alert(true));
   // Use the default hibernate thresholds.
   constexpr auto hibernate = Max17048::HibernateThresholds{
      .hibernate_rate = 26.624f, .active_voltage_mv = 60};
   check("write_hibernate_thresholds", battery_monitor.write_hibernate_thresholds(hibernate));
   // Default battery model at 20°C. Update this as the temperature changes for best accuracy.
   check("write_rcomp", battery_monitor.write_rcomp(0x97));
   // Start with the reset indicator and any stale alerts cleared.
   check("clear_alerts", battery_monitor.clear_alerts());
}

int main()
{
   stdio_init_all();
   I2cGpios::set_function(ptl::GpioFunction::i2c);

   if (not I2c::init(ptl::I2cSpeed::fast))
   {
      while (true)
      {
         std::printf("I2C init failed \n");
         sleep_ms(TIME_DELAY_MS);
      }
   }

   auto battery_monitor = Max17048{};
   configure(battery_monitor);

   while (true)
   {
      if (auto version = battery_monitor.read_version())
      {
         std::printf("Version: 0x%02X\n", version.value());
      }
      else
      {
         std::printf("Could not communicate with device!");
      }

      if (auto charge = battery_monitor.read_precise_charge())
      {
         std::printf("Battery Percentage: %f\n", charge.value());
      }

      if (auto alerts = battery_monitor.read_alerts())
      {
         std::printf("Alerts [reset_indicator]: %i\n", alerts->reset_indicator);
         std::printf("Alerts [voltage_high]: %i\n", alerts->voltage_high);
         std::printf("Alerts [voltage_low]: %i\n", alerts->voltage_low);
         std::printf("Alerts [voltage_reset]: %i\n", alerts->voltage_reset);
         std::printf("Alerts [soc_low]: %i\n", alerts->soc_low);
         std::printf("Alerts [soc_change]: %i\n", alerts->soc_change);

         // Clear the flags and release the ALRT pin once they have been handled.
         if (
            alerts->reset_indicator or alerts->voltage_high or alerts->voltage_low or
            alerts->voltage_reset or alerts->soc_low or alerts->soc_change)
         {
            check("clear_alerts", battery_monitor.clear_alerts());
         }
      }

      if (auto threshold = battery_monitor.read_low_charge_threshold())
      {
         std::printf("Low charge threshold: %u%%\n", threshold.value());
      }

      if (auto rcomp = battery_monitor.read_rcomp())
      {
         std::printf("RCOMP: 0x%02X\n", rcomp.value());
      }

      if (auto hibernating = battery_monitor.is_hibernating())
      {
         std::printf("Hibernating: %i\n", hibernating.value());
      }

      if (auto hibernate = battery_monitor.read_hibernate_thresholds())
      {
         std::printf(
            "Hibernate thresholds: rate = %f%%/hr, active = %u mV\n", hibernate->hibernate_rate,
            hibernate->active_voltage_mv);
      }

      if (auto valerts = battery_monitor.read_voltage_alerts())
      {
         std::printf("VoltageAlerts: min = %i, max = %i \n", valerts->min, valerts->max);
      }

      if (auto id = battery_monitor.read_id())
      {
         std::printf("ID: %i\n", id.value());
      }

      if (auto vreset = battery_monitor.read_vreset_id())
      {
         std::printf("VRESET[ID]: %i\n", vreset->id);
         std::printf("VRESET: %i \n", vreset->voltage_level);
         std::printf("VRESET[DIS]: %i \n", vreset->disable_analog_comparator);
      }

      if (auto crate = battery_monitor.read_charge_rate())
      {
         std::printf("CRATE: %f\n", crate.value());
      }

      sleep_ms(TIME_DELAY_MS);
   }
}
