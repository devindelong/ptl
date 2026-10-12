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

/**
 * @brief Inverts a group of GPIO outputs for the lifetime of a scope.
 *
 * The constructor toggles every pin's output level and the destructor toggles it back, so the
 * pins mark exactly how long the scope ran. This is useful for timing code with a logic analyzer
 * or oscilloscope:
 *
 * @code
 * GpioGroup<15>::init();
 * GpioGroup<15>::set_direction_output();
 *
 * {
 *    ScopedGpio<15> marker; // pin 15 goes high
 *    do_work();
 * }                         // pin 15 goes low
 * @endcode
 *
 * The pins must already be set up as SIO outputs; ScopedGpio does not configure them. Each
 * toggle is a single write, so the overhead is one instruction at each end on RP2350.
 *
 * The original levels are only restored if nothing else changes the pins during the scope.
 * Nesting two ScopedGpio objects on the same pin makes the inner one invert the pin back, so
 * both edges appear inside the outer scope's pulse.
 *
 * Not copyable or movable, so exactly one toggle-back happens per toggle.
 *
 * @tparam Gpios The GPIO numbers to toggle. Must contain at least one valid GPIO.
 */
template <GpioIndex... Gpios>
class ScopedGpio
{
public:
   /**
    * @brief Toggles the output level of every pin in the group.
    *
    * Marked [[nodiscard]] so that a discarded temporary, such as <tt>ScopedGpio<15>{};</tt>,
    * gives a warning: it would toggle the pins and immediately toggle them back.
    */
   [[nodiscard]] explicit ScopedGpio() { gpio_group_.toggle_output(); }

   /**
    * @brief Toggles the output level of every pin in the group back.
    */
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
