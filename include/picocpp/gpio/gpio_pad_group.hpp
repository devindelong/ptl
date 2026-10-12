/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/gpio/gpio_pad.hpp"
#include "picocpp/gpio/gpio_traits.hpp"

#include <array>
#include <cstddef>

namespace picocpp
{

// Applies pad settings to a group of gpios. Each pad has its own register, so every
// operation is one register access per gpio. Getters return one entry per gpio, in the
// order the gpios were given.
template <GpioIndex... Gpios>
   requires(all_valid_gpio_indices<Gpios...> and sizeof...(Gpios) > 0)
class GpioPadGroup
{
public:
   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Gpios); }

   [[nodiscard]] static consteval auto indices() noexcept -> std::array<GpioIndex, size()>
   {
      return {Gpios...};
   }

   // ------------------------------------------------------------------------------------
   // Input enable
   // ------------------------------------------------------------------------------------

   static auto enable_input() noexcept -> void { (GpioPad<Gpios>::enable_input(), ...); }

   static auto disable_input() noexcept -> void { (GpioPad<Gpios>::disable_input(), ...); }

   [[nodiscard]] static auto input_enabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::input_enabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Output disable
   // ------------------------------------------------------------------------------------

   static auto enable_output() noexcept -> void { (GpioPad<Gpios>::enable_output(), ...); }

   static auto disable_output() noexcept -> void { (GpioPad<Gpios>::disable_output(), ...); }

   [[nodiscard]] static auto output_disabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::output_disabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Isolation
   // ------------------------------------------------------------------------------------

#if HAS_PADS_BANK0_ISOLATION
   static auto isolate() noexcept -> void { (GpioPad<Gpios>::isolate(), ...); }
#endif

   static auto remove_isolation() noexcept -> void { (GpioPad<Gpios>::remove_isolation(), ...); }

   [[nodiscard]] static auto is_isolated() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_isolated()...};
   }

   // ------------------------------------------------------------------------------------
   // Pulls
   // ------------------------------------------------------------------------------------

   static auto set_pull(gpio_pull pull) noexcept -> void { (GpioPad<Gpios>::set_pull(pull), ...); }

   [[nodiscard]] static auto get_pull() noexcept -> std::array<gpio_pull, size()>
   {
      return {GpioPad<Gpios>::get_pull()...};
   }

   [[nodiscard]] static auto is_pulled_up() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_pulled_up()...};
   }

   [[nodiscard]] static auto is_pulled_down() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_pulled_down()...};
   }

   // ------------------------------------------------------------------------------------
   // Hysteresis
   // ------------------------------------------------------------------------------------

   static auto enable_input_hysteresis() noexcept -> void
   {
      (GpioPad<Gpios>::enable_input_hysteresis(), ...);
   }

   static auto disable_input_hysteresis() noexcept -> void
   {
      (GpioPad<Gpios>::disable_input_hysteresis(), ...);
   }

   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::input_hysteresis_enabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Slew rate
   // ------------------------------------------------------------------------------------

   static auto set_slew_rate(gpio_slew_rate slew) noexcept -> void
   {
      (GpioPad<Gpios>::set_slew_rate(slew), ...);
   }

   [[nodiscard]] static auto get_slew_rate() noexcept -> std::array<gpio_slew_rate, size()>
   {
      return {GpioPad<Gpios>::get_slew_rate()...};
   }

   // ------------------------------------------------------------------------------------
   // Drive strength
   // ------------------------------------------------------------------------------------

   static auto set_drive_strength(gpio_drive_strength drive) noexcept -> void
   {
      (GpioPad<Gpios>::set_drive_strength(drive), ...);
   }

   [[nodiscard]] static auto get_drive_strength() noexcept
      -> std::array<gpio_drive_strength, size()>
   {
      return {GpioPad<Gpios>::get_drive_strength()...};
   }
};

} // namespace picocpp
