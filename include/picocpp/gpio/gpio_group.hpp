/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "picocpp/bit.hpp"
#include "picocpp/gpio/constants.hpp"
#include "picocpp/gpio/gpio_function.hpp"
#include "picocpp/gpio/gpio_irq.hpp"
#include "picocpp/gpio/gpio_pad.hpp"
#include "picocpp/gpio/gpio_pad_group.hpp"
#include "picocpp/gpio/gpio_traits.hpp"
#include "picocpp/system.hpp"

#if PICOCPP_HAVE_GPIO_COPROCESSOR
#   include "picocpp/gpio/gpio_coprocessor.hpp"
#endif

#include <hardware/address_mapped.h>
#include <hardware/structs/iobank0.h>
#include <hardware/structs/sio.h>

#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace picocpp
{

/**
 * @brief Compile-time interface to a group of bank 0 GPIOs that are driven together.
 *
 * All members are static. Direction and output changes use one mask for the whole group, so the
 * pins change together: one coprocessor instruction on RP2350, or one write to each 32-bit SIO
 * register the group uses on RP2040. Like BasicGpio, direction and output only affect pins while
 * GpioFunction::sio is selected.
 *
 * Reads come in two forms: a raw word with each GPIO at its own bit position, or an array with
 * one value per GPIO in template-argument order.
 *
 * Pad settings are forwarded to GpioPadGroup and are applied one pin at a time.
 *
 * @tparam Gpios The GPIO numbers in the group. Must contain at least one valid GPIO.
 */
template <GpioIndex... Gpios>
   requires(all_valid_gpio_indices<Gpios...> and sizeof...(Gpios) > 0)
class GpioGroup
{
   // Mask type based on whether we are using the high and low registers or just the low
   // register.
   using mask_type = std::conditional_t<has_high_gpio_register, std::uint64_t, std::uint32_t>;

#if PICOCPP_HAVE_GPIO_COPROCESSOR
   // Switch between high/low.
   using gpio_coprocessor_type = std::conditional_t<
      all_gpios_in_high_register<Gpios...>,
      GpioProcessor::High,
      std::conditional_t<
         all_gpios_in_low_register<Gpios...>,
         GpioProcessor::Low,
         GpioProcessor::HighLow>>;

   using coprocessor_value_type = gpio_coprocessor_type::value_type;
#endif
   using pad_group_type = GpioPadGroup<Gpios...>;
   using irq_type = GpioIrq<Gpios...>;

   // Mask of all the gpio indices bitwise or'ed together.
   static constexpr auto gpio_mask_ = mask_type{bit_mask<mask_type>(Gpios...)};

public:
   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   /**
    * @brief Prepares every pin for use as a software-controlled GPIO.
    *
    * Sets the direction to input and the output level to low, then selects GpioFunction::sio.
    * Setting the level low first means a later switch to output starts low.
    */
   static auto init() noexcept -> void
   {
      set_direction_input();
      output_low();
      set_function(GpioFunction::sio);
   }

   /**
    * @brief Disconnects every pin from all peripherals by selecting GpioFunction::none.
    *
    * Pad settings such as pulls are left unchanged.
    */
   static auto deinit() noexcept -> void { set_function(GpioFunction::none); }

   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the group's bit mask.
    * @return A mask where bit @e n is set for each GPIO @e n in the group.
    */
   [[nodiscard]] static consteval auto mask() noexcept -> mask_type { return gpio_mask_; }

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
   // Setters
   // ------------------------------------------------------------------------------------

   /**
    * @brief Selects which peripheral controls every pin in the group.
    *
    * Does the same as BasicGpio::set_function() for each pin, in template-argument order.
    *
    * @param function The function to select.
    */
   static auto set_function(GpioFunction function) noexcept -> void
   {
      const auto ctrl = shl(
         static_cast<std::uint32_t>(std::to_underlying(function)), IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
      (set_function_<Gpios>(ctrl), ...);
   }

   // ------------------------------------------------------------------------------------
   // Direction (Input/Output)
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets every pin's direction to output.
    */
   static auto set_direction_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_enable(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
#endif
   }

   /**
    * @brief Sets every pin's direction to input.
    */
   static auto set_direction_input() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_enable(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
#endif
   }

   /**
    * @brief Switches every pin's direction between input and output.
    */
   static auto toggle_direction() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output_enable(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_oe_togl, sio_hw->gpio_hi_oe_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Output
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets every pin's output level high.
    */
   static auto output_high() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
#endif
   }

   /**
    * @brief Sets every pin's output level low.
    */
   static auto output_low() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
#endif
   }

   /**
    * @brief Inverts every pin's output level.
    */
   static auto toggle_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_togl, sio_hw->gpio_hi_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Read Words
   // ------------------------------------------------------------------------------------

   /**
    * @brief Reads the level on every pin as a word.
    * @return A mask where bit @e n holds GPIO @e n. Bits for other GPIOs are 0.
    */
   [[nodiscard]] static auto read_input_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return from_coprocessor_(gpio_coprocessor_type::read_input());
#else
      return read_registers_(sio_hw->gpio_in, sio_hw->gpio_hi_in);
#endif
   }

   /**
    * @brief Reads the output level SIO is set to drive on every pin, as a word.
    * @return A mask where bit @e n holds GPIO @e n. Bits for other GPIOs are 0.
    */
   [[nodiscard]] static auto read_output_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return from_coprocessor_(gpio_coprocessor_type::read_output());
#else
      return read_registers_(sio_hw->gpio_out, sio_hw->gpio_hi_out);
#endif
   }

   /**
    * @brief Reads every pin's direction as a word. A set bit means output.
    * @return A mask where bit @e n holds GPIO @e n. Bits for other GPIOs are 0.
    */
   [[nodiscard]] static auto read_direction_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return from_coprocessor_(gpio_coprocessor_type::read_output_enable());
#else
      return read_registers_(sio_hw->gpio_oe, sio_hw->gpio_hi_oe);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Read Arrays
   // ------------------------------------------------------------------------------------

   /**
    * @brief Reads the level on every pin.
    *
    * Requires the pads' input buffers to be enabled; set_function() and init() enable them.
    *
    * @return One value per GPIO, in template-argument order. True means high.
    */
   [[nodiscard]] static auto read_input() noexcept -> std::array<bool, size()>
   {
      return gather_(read_input_word());
   }

   /**
    * @brief Reads the output level SIO is set to drive on every pin.
    *
    * This is the stored output level, not the pins. Use read_input() for the actual pin levels.
    *
    * @return One value per GPIO, in template-argument order. True means high.
    */
   [[nodiscard]] static auto read_output() noexcept -> std::array<bool, size()>
   {
      return gather_(read_output_word());
   }

   /**
    * @brief Reads every pin's direction.
    * @return One value per GPIO, in template-argument order. True means output.
    */
   [[nodiscard]] static auto read_direction() noexcept -> std::array<bool, size()>
   {
      return gather_(read_direction_word());
   }

   // ------------------------------------------------------------------------------------
   // Pads
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the pull resistors of every pad.
    * @param pull The pull configuration.
    * @see GpioPad::set_pull
    */
   static auto set_pull(GpioPull pull) noexcept -> void { pad_group_type::set_pull(pull); }

   /**
    * @brief Gets the pull resistor configuration of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_pull() noexcept -> std::array<GpioPull, size()>
   {
      return pad_group_type::get_pull();
   }

   /**
    * @brief Checks which pads have the pull-up enabled, including bus keep.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto is_pulled_up() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::is_pulled_up();
   }

   /**
    * @brief Checks which pads have the pull-down enabled, including bus keep.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto is_pulled_down() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::is_pulled_down();
   }

   /**
    * @brief Enables the input Schmitt trigger of every pad.
    * @see GpioPad::enable_input_hysteresis
    */
   static auto enable_input_hysteresis() noexcept -> void
   {
      pad_group_type::enable_input_hysteresis();
   }

   /**
    * @brief Disables the input Schmitt trigger of every pad.
    */
   static auto disable_input_hysteresis() noexcept -> void
   {
      pad_group_type::disable_input_hysteresis();
   }

   /**
    * @brief Checks which pads have the input Schmitt trigger enabled.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::input_hysteresis_enabled();
   }

   /**
    * @brief Sets the output slew rate of every pad.
    * @param slew The slew rate.
    * @see gpio_slew_rate
    */
   static auto set_slew_rate(GpioSlewRate slew) noexcept -> void
   {
      pad_group_type::set_slew_rate(slew);
   }

   /**
    * @brief Gets the output slew rate of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_slew_rate() noexcept -> std::array<GpioSlewRate, size()>
   {
      return pad_group_type::get_slew_rate();
   }

   /**
    * @brief Sets the output drive strength of every pad.
    * @param drive The drive strength.
    * @see GpioDriveStrength
    */
   static auto set_drive_strength(GpioDriveStrength drive) noexcept -> void
   {
      pad_group_type::set_drive_strength(drive);
   }

   /**
    * @brief Gets the output drive strength of every pad.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto get_drive_strength() noexcept -> std::array<GpioDriveStrength, size()>
   {
      return pad_group_type::get_drive_strength();
   }

   // ------------------------------------------------------------------------------------
   // Interrupts
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the function called when any pin in the group raises an interrupt.
    *
    * The callback receives the GPIO number, so one function can serve the whole group. Set it
    * before enabling the interrupts, and change it only while they are disabled.
    *
    * @param callback The function to call, or nullptr to remove it.
    * @param context Passed to the callback unchanged.
    * @see GpioIrq
    */
   static auto set_irq_callback(gpio_irq_callback callback, void* context = nullptr) noexcept
      -> void
   {
      irq_type::set_callback(callback, context);
   }

   /**
    * @brief Removes the interrupt callback from every pin in the group.
    */
   static auto clear_irq_callback() noexcept -> void { irq_type::clear_callback(); }

   /**
    * @brief Enables interrupt events for every pin on the calling core.
    *
    * One write per interrupt register the group uses (8 GPIOs per register). Stale edge
    * events are acknowledged first.
    *
    * @param events The events to enable. Events that are already enabled stay enabled.
    * @see BasicGpio::enable_irq
    */
   static auto enable_irq(gpio_irq_event events) noexcept -> void { irq_type::enable(events); }

   /**
    * @brief Disables interrupt events for every pin on the calling core.
    * @param events The events to disable. Other events stay enabled.
    */
   static auto disable_irq(gpio_irq_event events = gpio_irq_event::all) noexcept -> void
   {
      irq_type::disable(events);
   }

   /**
    * @brief Gets the interrupt events enabled for every pin on the calling core.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto irq_enabled_events() noexcept -> std::array<gpio_irq_event, size()>
   {
      return irq_type::enabled_events();
   }

   /**
    * @brief Gets the interrupt events pending for every pin on the calling core.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto pending_irq_events() noexcept -> std::array<gpio_irq_event, size()>
   {
      return irq_type::pending_events();
   }

   /**
    * @brief Acknowledges edge events for every pin. Level events are ignored.
    * @param events The events to acknowledge.
    */
   static auto acknowledge_irq(gpio_irq_event events = gpio_irq_event::edge_any) noexcept -> void
   {
      irq_type::acknowledge(events);
   }

   /**
    * @brief Forces interrupt events for every pin on the calling core.
    *
    * Forced events cannot be acknowledged, so the callback must call unforce_irq(), or the
    * interrupt fires again as soon as it returns.
    *
    * @param events The events to force.
    */
   static auto force_irq(gpio_irq_event events) noexcept -> void { irq_type::force(events); }

   /**
    * @brief Stops forcing interrupt events for every pin on the calling core.
    * @param events The events to stop forcing.
    */
   static auto unforce_irq(gpio_irq_event events = gpio_irq_event::all) noexcept -> void
   {
      irq_type::unforce(events);
   }

private:
#if PICOCPP_HAVE_GPIO_COPROCESSOR
   [[nodiscard]] static constexpr auto to_coprocessor_(mask_type value) noexcept
      -> coprocessor_value_type
   {
      if constexpr (all_gpios_in_high_register<Gpios...>)
      {
         return shr(static_cast<coprocessor_value_type>(value), gpio_register_bits);
      }
      else
      {
         return static_cast<coprocessor_value_type>(value);
      }
   }

   // coprocessor result -> group mask, keeping only the group's bits (matches read_registers_)
   [[nodiscard]] static constexpr auto from_coprocessor_(coprocessor_value_type value) noexcept
      -> mask_type
   {
      if constexpr (all_gpios_in_high_register<Gpios...>)
      {
         return shl(static_cast<mask_type>(value), gpio_register_bits) & gpio_mask_;
      }
      else
      {
         return static_cast<mask_type>(value) & gpio_mask_;
      }
   }
#endif

   [[nodiscard]] static auto read_registers_(io_ro_32& low_reg, io_ro_32& high_reg) noexcept
      -> mask_type
   {
      auto result = mask_type{};
      if constexpr (any_gpio_in_low_register<Gpios...>)
      {
         result = static_cast<mask_type>(low_reg);
      }

      if constexpr (any_gpio_in_high_register<Gpios...>)
      {
         result |= shl(static_cast<mask_type>(high_reg), gpio_register_bits);
      }
      return result & gpio_mask_;
   }

   static auto write_registers_(io_rw_32& low_reg, io_rw_32& high_reg) noexcept -> void
   {
      if constexpr (any_gpio_in_low_register<Gpios...>)
      {
         low_reg = static_cast<std::uint32_t>(gpio_mask_);
      }

      if constexpr (any_gpio_in_high_register<Gpios...>)
      {
         high_reg = static_cast<std::uint32_t>(shr(gpio_mask_, gpio_register_bits));
      }
   }

   // Same sequence as BasicGpio::set_function, for one pin of the group.
   template <GpioIndex Index>
   static auto set_function_(std::uint32_t ctrl) noexcept -> void
   {
      // Set input enable on, output disable off
      GpioPad<Index>::enable_input();
      GpioPad<Index>::enable_output();
      // Zero all fields apart from fsel; we want this IO to do what the peripheral tells it.
      // This doesn't affect e.g. pullup/pulldown, as these are in pad controls.
      io_bank0_hw->io[Index].ctrl = ctrl;
      // Remove pad isolation now that the correct peripheral is in control of the pad
      GpioPad<Index>::remove_isolation();
   }

   [[nodiscard]] static constexpr auto gather_(mask_type register_value) noexcept
      -> std::array<bool, size()>
   {
      return {static_cast<bool>(bits_at(register_value, Gpios))...};
   }
};

} // namespace picocpp
