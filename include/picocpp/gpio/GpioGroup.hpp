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
#include "picocpp/bit.hpp"
#include "picocpp/system.hpp"

#if PICOCPP_HAVE_GPIO_COPROCESSOR
#   include "picocpp/gpio/GpioCoprocessor.hpp"
#endif

#include <hardware/address_mapped.h>
#include <hardware/gpio.h>

#include <array>
#include <type_traits>
#include <utility>

namespace picocpp
{

///
/// Concepts
///

// All that is currently needed.
using GpioIndex = std::uint8_t;

// Concept to check if the gpio number is valid.
template <GpioIndex Gpio>
concept valid_gpio_index = std::cmp_less(Gpio, system::num_bank0_gpios);

// Concept to check if all gpio numbers in the goupp are valid.
template <GpioIndex... Gpios>
concept all_valid_gpio_indices = (... and valid_gpio_index<Gpios>);

///
/// Traits
///

template <GpioIndex Gpio>
   requires valid_gpio_index<Gpio>
struct GpioTraits
{
   static constexpr auto index = Gpio;
   static constexpr auto in_low_register = bool{Gpio < 32};
   static constexpr auto in_high_register = bool{Gpio >= 32};
   static constexpr auto bit = std::uint8_t{Gpio % 32};
   static constexpr auto bit_mask = std::uint32_t{1} << bit;
};

template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_low_register = (... or GpioTraits<Gpios>::in_low_register);

template <GpioIndex... Gpios>
inline constexpr auto any_gpio_in_high_register = (... or GpioTraits<Gpios>::in_high_register);

template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_low_register = (... and GpioTraits<Gpios>::in_low_register);

template <GpioIndex... Gpios>
inline constexpr auto all_gpios_in_high_register = (... and GpioTraits<Gpios>::in_high_register);

///
/// Constants
///

// Constants to check for high register usage.
inline constexpr auto num_gpio_registers = std::size_t{system::num_bank0_gpios > 32 ? 2 : 1};
inline constexpr auto has_high_gpio_register = bool{num_gpio_registers == 2};

///
/// Begin Class
///

// Class to represent a group of gpios.
template <GpioIndex... Gpios>
   requires(all_valid_gpio_indices<Gpios...> and sizeof...(Gpios) > 0)
class GpioGroup
{
   // Mask type based on whether we are using the high and low registers or just the low register.
   using mask_type = std::conditional_t<has_high_gpio_register, std::uint64_t, std::uint32_t>;

   // Switch between high/low.
   using gpio_coprocessor_type = std::conditional_t<
      any_gpio_in_high_register<Gpios...>,
      GpioProcessor::HighLow,
      GpioProcessor::Low>;

   // Mask of all the gpio indices bitwise or'ed together.
   static constexpr auto gpio_mask_ = mask_type{bit_mask<mask_type>(Gpios...)};

public:
   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   auto init() noexcept -> void
   {
      set_direction_input();
      output_low();
      set_function(GpioFunction::SIO);
   }

   auto deinit() noexcept -> void { set_function(GpioFunction::NONE); }

   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   // [[nodiscard]] constexpr auto pins() const noexcept -> pin_list_type { return pin_list_; }
   [[nodiscard]] static consteval auto mask() noexcept -> mask_type { return gpio_mask_; }

   // Get the number of pins in the group.
   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Gpios); }

   // Get the list of pins.
   [[nodiscard]] static consteval auto pins() noexcept -> std::array<std::uint8_t, size()>
   {
      return {Gpios...};
   }

   // ------------------------------------------------------------------------------------
   // Setters
   // ------------------------------------------------------------------------------------

   static auto set_function(GpioFunction function) -> void
   {
      const auto fn = static_cast<gpio_function_t>(function);
      (gpio_set_function(Gpios, fn), ...);
   }

   // ------------------------------------------------------------------------------------
   // Direction (Input/Output)
   // ------------------------------------------------------------------------------------

   static auto set_direction_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_enable(gpio_mask_);
#else
      write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
#endif
   }

   static auto set_direction_input() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_enable(gpio_mask_);
#else
      write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
#endif
   }

   static auto toggle_direction() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output_enable(gpio_mask_);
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
      gpio_coprocessor_type::set_output(gpio_mask_);
#else
      write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
#endif
   }

   static auto output_low() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output(gpio_mask_);
#else
      write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
#endif
   }

   static auto toggle_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output(gpio_mask_);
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
      return gpio_coprocessor_type::read_input();
#else
      return read_registers_(sio_hw->gpio_in, sio_hw->gpio_hi_in);
#endif
   }

   [[nodiscard]] static auto read_output_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return gpio_coprocessor_type::read_output();
#else
      return read_registers_(sio_hw->gpio_out, sio_hw->gpio_hi_out);
#endif
   }

   [[nodiscard]] static auto read_direction_word() noexcept -> mask_type
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      return gpio_coprocessor_type::read_output_enable();
#else
      return read_registers_(sio_hw->gpio_oe, sio_hw->gpio_hi_oe);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Reads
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

private:
   [[nodiscard]] static auto read_registers_(io_ro_32& low_reg, io_ro_32& high_reg) noexcept
      -> mask_type
   {
      auto retval = mask_type{};
      if constexpr (any_gpio_in_low_register<Gpios...>)
      {
         retval = static_cast<mask_type>(low_reg);
      }

      if constexpr (any_gpio_in_high_register<Gpios...>)
      {
         retval |= shl(static_cast<mask_type>(high_reg), 32u);
      }
      return retval & gpio_mask_;
   }

   static auto write_registers_(io_rw_32& low_reg, io_rw_32& high_reg) noexcept -> void
   {
      if constexpr (any_gpio_in_low_register<Gpios...>)
      {
         low_reg = static_cast<std::uint32_t>(gpio_mask_);
      }

      if constexpr (any_gpio_in_high_register<Gpios...>)
      {
         high_reg = static_cast<std::uint32_t>(shr(gpio_mask_, 32u));
      }
   }

   [[nodiscard]] static constexpr auto gather_(mask_type register_value) noexcept
      -> std::array<bool, size()>
   {
      return {static_cast<bool>(bits_at(register_value, Gpios))...};
   }
};

} // namespace picocpp
