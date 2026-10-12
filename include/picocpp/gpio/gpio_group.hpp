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

// Class to represent a group of gpios.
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

   // Mask of all the gpio indices bitwise or'ed together.
   static constexpr auto gpio_mask_ = mask_type{bit_mask<mask_type>(Gpios...)};

public:
   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   static auto init() noexcept -> void
   {
      set_direction_input();
      output_low();
      set_function(gpio_function::sio);
   }

   static auto deinit() noexcept -> void { set_function(gpio_function::none); }

   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   [[nodiscard]] static consteval auto mask() noexcept -> mask_type { return gpio_mask_; }

   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Gpios); }

   [[nodiscard]] static consteval auto indices() noexcept -> std::array<GpioIndex, size()>
   {
      return {Gpios...};
   }

   // ------------------------------------------------------------------------------------
   // Setters
   // ------------------------------------------------------------------------------------

   static auto set_function(gpio_function function) noexcept -> void
   {
      const auto ctrl = shl(
         static_cast<std::uint32_t>(std::to_underlying(function)), IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
      (set_function_<Gpios>(ctrl), ...);
   }

   // ------------------------------------------------------------------------------------
   // Direction (Input/Output)
   // ------------------------------------------------------------------------------------

   static auto set_direction_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_enable(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
#endif
   }

   static auto set_direction_input() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_enable(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
#endif
   }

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

   static auto output_high() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
#endif
   }

   static auto output_low() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output(to_coprocessor_(gpio_mask_));
#else
      write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
#endif
   }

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

   [[nodiscard]] static auto read_input_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return from_coprocessor_(gpio_coprocessor_type::read_input());
#else
      return read_registers_(sio_hw->gpio_in, sio_hw->gpio_hi_in);
#endif
   }

   [[nodiscard]] static auto read_output_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return from_coprocessor_(gpio_coprocessor_type::read_output());
#else
      return read_registers_(sio_hw->gpio_out, sio_hw->gpio_hi_out);
#endif
   }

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

   [[nodiscard]] static auto read_input() noexcept -> std::array<bool, size()>
   {
      return gather_(read_input_word());
   }

   [[nodiscard]] static auto read_output() noexcept -> std::array<bool, size()>
   {
      return gather_(read_output_word());
   }

   [[nodiscard]] static auto read_direction() noexcept -> std::array<bool, size()>
   {
      return gather_(read_direction_word());
   }

   // ------------------------------------------------------------------------------------
   // Pads
   // ------------------------------------------------------------------------------------

   static auto set_pull(gpio_pull pull) noexcept -> void { pad_group_type::set_pull(pull); }

   [[nodiscard]] static auto get_pull() noexcept -> std::array<gpio_pull, size()>
   {
      return pad_group_type::get_pull();
   }

   [[nodiscard]] static auto is_pulled_up() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::is_pulled_up();
   }

   [[nodiscard]] static auto is_pulled_down() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::is_pulled_down();
   }

   static auto enable_input_hysteresis() noexcept -> void
   {
      pad_group_type::enable_input_hysteresis();
   }

   static auto disable_input_hysteresis() noexcept -> void
   {
      pad_group_type::disable_input_hysteresis();
   }

   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> std::array<bool, size()>
   {
      return pad_group_type::input_hysteresis_enabled();
   }

   static auto set_slew_rate(gpio_slew_rate slew) noexcept -> void
   {
      pad_group_type::set_slew_rate(slew);
   }

   [[nodiscard]] static auto get_slew_rate() noexcept -> std::array<gpio_slew_rate, size()>
   {
      return pad_group_type::get_slew_rate();
   }

   static auto set_drive_strength(gpio_drive_strength drive) noexcept -> void
   {
      pad_group_type::set_drive_strength(drive);
   }

   [[nodiscard]] static auto get_drive_strength() noexcept
      -> std::array<gpio_drive_strength, size()>
   {
      return pad_group_type::get_drive_strength();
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

   // coprocessor result -> group mask
   [[nodiscard]] static constexpr auto from_coprocessor_(coprocessor_value_type value) noexcept
      -> mask_type
   {
      if constexpr (all_gpios_in_high_register<Gpios...>)
      {
         return shl(static_cast<mask_type>(value), gpio_register_bits);
      }
      else
      {
         return static_cast<mask_type>(value);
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
