/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/gpio/gpio_group.hpp"
#include "picocpp/gpio/gpio_traits.hpp"

#include <hardware/gpio.h>

namespace picocpp
{

template <GpioIndex... Gpios>
class ScopedGpio
{
public:
   [[nodiscard]] explicit ScopedGpio() { gpio_group_.toggle_output(); }

   ~ScopedGpio() noexcept { gpio_group_.toggle_output(); }

   // Disable copy and move constructors.
   ScopedGpio(const ScopedGpio&) = delete;
   ScopedGpio& operator=(const ScopedGpio&) = delete;
   ScopedGpio(ScopedGpio&&) = delete;
   ScopedGpio& operator=(ScopedGpio&&) = delete;

private:
   [[no_unique_address]] GpioGroup<Gpios...> gpio_group_;
};
} // namespace picocpp
