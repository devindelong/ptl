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

/**
 * @brief Electrical settings for a group of bank 0 GPIO pads.
 *
 * Applies the GpioPad operations to every GPIO in the group. Each pad has its own register,
 * so every operation is one register access per GPIO, in template-argument order. Getters
 * return one value per GPIO, in the same order.
 *
 * @tparam Gpios The GPIO numbers in the group. Must contain at least one valid GPIO.
 */
template <GpioIndex... Gpios>
   requires(all_valid_gpio_indices<Gpios...> and sizeof...(Gpios) > 0)
class GpioPadGroup
{
public:
   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the number of GPIOs in the group.
    * @return The number of GPIOs.
    */
   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Gpios); }

   /**
    * @brief Gets the GPIO numbers in the group.
    * @return The GPIO numbers, in template-argument order.
    */
   [[nodiscard]] static consteval auto indices() noexcept -> std::array<GpioIndex, size()>
   {
      return {Gpios...};
   }

   // ------------------------------------------------------------------------------------
   // Input enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the input buffer of every pad.
    * @see GpioPad::enable_input
    */
   static auto enable_input() noexcept -> void { (GpioPad<Gpios>::enable_input(), ...); }

   /**
    * @brief Disables the input buffer of every pad.
    * @see GpioPad::disable_input
    */
   static auto disable_input() noexcept -> void { (GpioPad<Gpios>::disable_input(), ...); }

   /**
    * @brief Checks which pads have their input buffer enabled.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto input_enabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::input_enabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Output disable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Clears the output-disable override of every pad.
    * @see GpioPad::enable_output
    */
   static auto enable_output() noexcept -> void { (GpioPad<Gpios>::enable_output(), ...); }

   /**
    * @brief Forces the output driver of every pad off.
    * @see GpioPad::disable_output
    */
   static auto disable_output() noexcept -> void { (GpioPad<Gpios>::disable_output(), ...); }

   /**
    * @brief Checks which pads have their output driver forced off.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto output_disabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::output_disabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Isolation
   // ------------------------------------------------------------------------------------

#if HAS_PADS_BANK0_ISOLATION
   /**
    * @brief Isolates every pad (RP2350 only).
    * @see GpioPad::isolate
    */
   static auto isolate() noexcept -> void { (GpioPad<Gpios>::isolate(), ...); }
#endif

   /**
    * @brief Removes isolation from every pad. Does nothing on RP2040.
    * @see GpioPad::remove_isolation
    */
   static auto remove_isolation() noexcept -> void { (GpioPad<Gpios>::remove_isolation(), ...); }

   /**
    * @brief Checks which pads are isolated.
    * @return One value per GPIO, in template-argument order. Always false on RP2040.
    */
   [[nodiscard]] static auto is_isolated() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_isolated()...};
   }

   // ------------------------------------------------------------------------------------
   // Pulls
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the pull resistors of every pad.
    * @param pull The pull configuration.
    */
   static auto set_pull(gpio_pull pull) noexcept -> void { (GpioPad<Gpios>::set_pull(pull), ...); }

   /**
    * @brief Gets the pull resistor configuration of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_pull() noexcept -> std::array<gpio_pull, size()>
   {
      return {GpioPad<Gpios>::get_pull()...};
   }

   /**
    * @brief Checks which pads have the pull-up enabled, including bus keep.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto is_pulled_up() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_pulled_up()...};
   }

   /**
    * @brief Checks which pads have the pull-down enabled, including bus keep.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto is_pulled_down() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::is_pulled_down()...};
   }

   // ------------------------------------------------------------------------------------
   // Hysteresis
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the input Schmitt trigger of every pad.
    * @see GpioPad::enable_input_hysteresis
    */
   static auto enable_input_hysteresis() noexcept -> void
   {
      (GpioPad<Gpios>::enable_input_hysteresis(), ...);
   }

   /**
    * @brief Disables the input Schmitt trigger of every pad.
    */
   static auto disable_input_hysteresis() noexcept -> void
   {
      (GpioPad<Gpios>::disable_input_hysteresis(), ...);
   }

   /**
    * @brief Checks which pads have the input Schmitt trigger enabled.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> std::array<bool, size()>
   {
      return {GpioPad<Gpios>::input_hysteresis_enabled()...};
   }

   // ------------------------------------------------------------------------------------
   // Slew rate
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the output slew rate of every pad.
    * @param slew The slew rate.
    */
   static auto set_slew_rate(gpio_slew_rate slew) noexcept -> void
   {
      (GpioPad<Gpios>::set_slew_rate(slew), ...);
   }

   /**
    * @brief Gets the output slew rate of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_slew_rate() noexcept -> std::array<gpio_slew_rate, size()>
   {
      return {GpioPad<Gpios>::get_slew_rate()...};
   }

   // ------------------------------------------------------------------------------------
   // Drive strength
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the output drive strength of every pad.
    * @param drive The drive strength.
    */
   static auto set_drive_strength(gpio_drive_strength drive) noexcept -> void
   {
      (GpioPad<Gpios>::set_drive_strength(drive), ...);
   }

   /**
    * @brief Gets the output drive strength of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_drive_strength() noexcept
      -> std::array<gpio_drive_strength, size()>
   {
      return {GpioPad<Gpios>::get_drive_strength()...};
   }
};

} // namespace picocpp
