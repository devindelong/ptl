/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/gpio/gpio_enums.hpp"
#include "ptl/gpio/gpio_group.hpp"

#include <cstddef>

namespace ptl
{

/**
 * @brief What a scoped GPIO does to its pins at the start and end of the scope.
 */
enum class ScopedGpioAction
{
   toggle, ///< Invert the pins at the start and invert them back at the end
   high,   ///< Drive the pins high at the start and low at the end
   low,    ///< Drive the pins low at the start and high at the end
};

namespace detail
{
/**
 * @brief A type whose static functions set its outputs high, low or inverted, such as Gpio and
 * GpioGroup.
 */
template <typename T>
concept has_gpio_outputs = requires {
   T::output_high();
   T::output_low();
   T::toggle_output();
};
} // namespace detail

/**
 * @brief Changes GPIO outputs for the lifetime of a scope.
 *
 * The constructor changes the outputs and the destructor changes them back, so the pins mark
 * exactly how long the scope ran. Useful for chip selects, and for timing code with a logic
 * analyzer or oscilloscope. Use the aliases rather than this class directly:
 *
 * | Alias                  | Start         | End          |
 * |------------------------|---------------|--------------|
 * | ScopedGpio<Pins...>       | toggle        | toggle back  |
 * | ScopedGpioHigh<Pins...>   | drive high    | drive low    |
 * | ScopedGpioLow<Pins...>    | drive low     | drive high   |
 *
 * @code
 * using ChipSelect = Gpio<12>;
 * using Markers = GpioGroup<1, 2, 7>;
 *
 * {
 *    auto cs = ScopedGpioLow<ChipSelect>{};             // pin 12 goes low
 *    auto marker = ScopedGpio<Markers, Gpio<9>>{};      // pins 1, 2, 7, then 9 toggle
 *    do_work();
 * }                                                     // and change back
 * @endcode
 *
 * Each type is changed with its own call, in template-argument order at both the start and the
 * end. For Gpio and GpioGroup each call is a single write, so the overhead is one instruction per
 * type at each end on RP2350. Pins in one GpioGroup change together; pins in different types
 * change one after another. Use a single GpioGroup when the pins must change at the same moment.
 *
 * The pins must already be set up as SIO outputs; this class does not configure them.
 *
 * High and low drive the opposite level at the end, whatever the level was before the scope. A
 * toggle restores the original levels only if nothing else changes the pins during the scope.
 * Nesting two toggling objects on the same pin makes the inner one invert the pin back, so both
 * edges appear inside the outer scope's pulse.
 *
 * Not copyable or movable, so the end action happens exactly once.
 *
 * @tparam Action What to do at the start and end of the scope.
 * @tparam Pins The pins to change: one or more types that satisfy detail::has_gpio_outputs.
 */
template <ScopedGpioAction Action, detail::has_gpio_outputs... Pins>
   requires(sizeof...(Pins) > 0)
class BasicScopedGpio
{
public:
   /**
    * @brief Applies the start action to the pins.
    *
    * Marked [[nodiscard]] so that a discarded temporary, such as
    * <tt>ScopedGpio<Gpio<15>>{};</tt>, gives a warning: it would change the pins and
    * immediately change them back.
    */
   [[nodiscard]] explicit BasicScopedGpio() noexcept
   {
      if constexpr (Action == ScopedGpioAction::toggle)
      {
         (Pins::toggle_output(), ...);
      }
      else if constexpr (Action == ScopedGpioAction::high)
      {
         (Pins::output_high(), ...);
      }
      else
      {
         (Pins::output_low(), ...);
      }
   }

   /**
    * @brief Applies the end action to the pins.
    */
   ~BasicScopedGpio() noexcept
   {
      if constexpr (Action == ScopedGpioAction::toggle)
      {
         (Pins::toggle_output(), ...);
      }
      else if constexpr (Action == ScopedGpioAction::high)
      {
         (Pins::output_low(), ...);
      }
      else
      {
         (Pins::output_high(), ...);
      }
   }

   // Disable copy and move constructors.
   BasicScopedGpio(const BasicScopedGpio&) = delete;
   BasicScopedGpio& operator=(const BasicScopedGpio&) = delete;
   BasicScopedGpio(BasicScopedGpio&&) = delete;
   BasicScopedGpio& operator=(BasicScopedGpio&&) = delete;
};

/// Toggles the pins for the lifetime of a scope. See BasicScopedGpio.
template <detail::has_gpio_outputs... Pins>
using ScopedGpio = BasicScopedGpio<ScopedGpioAction::toggle, Pins...>;

/// Drives the pins high for the lifetime of a scope, then low. See BasicScopedGpio.
template <detail::has_gpio_outputs... Pins>
using ScopedGpioHigh = BasicScopedGpio<ScopedGpioAction::high, Pins...>;

/// Drives the pins low for the lifetime of a scope, then high. See BasicScopedGpio.
template <detail::has_gpio_outputs... Pins>
using ScopedGpioLow = BasicScopedGpio<ScopedGpioAction::low, Pins...>;

/**
 * @brief Creates a scoped GPIO from GPIO numbers, with a chosen action.
 *
 * The pins become one GpioGroup, so they change together.
 *
 * @code
 * {
 *    auto cs = make_scoped_gpio<ScopedGpioAction::low, 12>(); // pin 12 goes low
 *    do_work();
 * }                                                          // pin 12 goes high
 * @endcode
 *
 * @tparam Action What to do at the start and end of the scope.
 * @tparam Gpios The GPIO numbers. Must contain at least one valid GPIO.
 * @return <tt>BasicScopedGpio<Action, GpioGroup<Gpios...>></tt>.
 */
template <ScopedGpioAction Action, std::size_t... Gpios>
[[nodiscard]] auto make_scoped_gpio() noexcept -> BasicScopedGpio<Action, GpioGroup<Gpios...>>
{
   return BasicScopedGpio<Action, GpioGroup<Gpios...>>{};
}

/**
 * @brief Creates a scoped GPIO from Gpio and GpioGroup types, with a chosen action.
 *
 * Each type changes with its own write, in template-argument order. See BasicScopedGpio.
 *
 * @code
 * using ChipSelect = Gpio<12>;
 *
 * {
 *    auto cs = make_scoped_gpio<ScopedGpioAction::low, ChipSelect>(); // pin 12 goes low
 *    do_work();
 * }                                                                  // pin 12 goes high
 * @endcode
 *
 * @tparam Action What to do at the start and end of the scope.
 * @tparam Pins One or more types that satisfy detail::has_gpio_outputs.
 * @return <tt>BasicScopedGpio<Action, Pins...></tt>.
 */
template <ScopedGpioAction Action, detail::has_gpio_outputs... Pins>
[[nodiscard]] auto make_scoped_gpio() noexcept -> BasicScopedGpio<Action, Pins...>
{
   return BasicScopedGpio<Action, Pins...>{};
}

/**
 * @brief Creates a toggling scoped GPIO from GPIO numbers.
 *
 * The same as <tt>make_scoped_gpio<ScopedGpioAction::toggle, Gpios...>()</tt>:
 *
 * @code
 * {
 *    auto marker = make_scoped_gpio<15, 16>(); // pins 15 and 16 toggle
 *    do_work();
 * }                                           // and toggle back
 * @endcode
 *
 * @tparam Gpios The GPIO numbers. Must contain at least one valid GPIO.
 * @return <tt>ScopedGpio<GpioGroup<Gpios...>></tt>.
 */
template <std::size_t... Gpios>
[[nodiscard]] auto make_scoped_gpio() noexcept -> ScopedGpio<GpioGroup<Gpios...>>
{
   return make_scoped_gpio<ScopedGpioAction::toggle, Gpios...>();
}

/**
 * @brief Creates a toggling scoped GPIO from Gpio and GpioGroup types.
 *
 * The same as <tt>make_scoped_gpio<ScopedGpioAction::toggle, Pins...>()</tt>:
 *
 * @code
 * using Marker = Gpio<15>;
 *
 * {
 *    auto marker = make_scoped_gpio<Marker>(); // pin 15 toggles
 *    do_work();
 * }                                           // and toggles back
 * @endcode
 *
 * @tparam Pins One or more types that satisfy detail::has_gpio_outputs.
 * @return <tt>ScopedGpio<Pins...></tt>.
 */
template <detail::has_gpio_outputs... Pins>
[[nodiscard]] auto make_scoped_gpio() noexcept -> ScopedGpio<Pins...>
{
   return make_scoped_gpio<ScopedGpioAction::toggle, Pins...>();
}
} // namespace ptl
