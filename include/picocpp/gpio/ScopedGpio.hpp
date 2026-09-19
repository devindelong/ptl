/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/Gpio.hpp"

#include <hardware/gpio.h>

namespace picocpp
{

// This implementation will change
class ScopedGpio
{
public:
   [[nodiscard]] explicit ScopedGpio(Gpio gpio, GpioOutput value) : gpio_{gpio}, value_{value}
   {
      gpio_.set_output(value_);
   }

   ~ScopedGpio() noexcept { gpio_.set_output(!value_); }

   // Disable copy and move constructors.
   ScopedGpio(const ScopedGpio&) = delete;
   ScopedGpio& operator=(const ScopedGpio&) = delete;
   ScopedGpio(ScopedGpio&&) = delete;
   ScopedGpio& operator=(ScopedGpio&&) = delete;

private:
   Gpio gpio_;
   GpioOutput value_;
};
} // namespace picocpp
