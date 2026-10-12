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
#include "picocpp/gpio/gpio_pad.hpp"
#include "picocpp/gpio/gpio_traits.hpp"
#include "picocpp/system.hpp"

#if PICOCPP_HAVE_GPIO_COPROCESSOR
#   include "picocpp/gpio/gpio_coprocessor.hpp"
#endif

#include <hardware/regs/addressmap.h>
#include <hardware/structs/iobank0.h>
#include <hardware/structs/padsbank0.h>
#include <hardware/structs/sio.h>

#include <cstdint>
#include <utility>

namespace picocpp
{

#if PICO_RP2040
enum class gpio_function_rp2040 : GpioRegister
{
   xip = GPIO_FUNC_XIP,
   spi = GPIO_FUNC_SPI,
   uart = GPIO_FUNC_UART,
   i2c = GPIO_FUNC_I2C,
   pwm = GPIO_FUNC_PWM,
   sio = GPIO_FUNC_SIO,
   pio0 = GPIO_FUNC_PIO0,
   pio1 = GPIO_FUNC_PIO1,
   gpck = GPIO_FUNC_GPCK,
   usb = GPIO_FUNC_USB,
   none = GPIO_FUNC_NULL
};

using gpio_function = gpio_function_rp2040;

#endif // PICO_RP2040

#if PICO_RP2350
enum class gpio_function_rp2350 : GpioRegister
{
   hstx = GPIO_FUNC_HSTX,
   spi = GPIO_FUNC_SPI,
   uart = GPIO_FUNC_UART,
   i2c = GPIO_FUNC_I2C,
   pwm = GPIO_FUNC_PWM,
   sio = GPIO_FUNC_SIO,
   pio0 = GPIO_FUNC_PIO0,
   pio1 = GPIO_FUNC_PIO1,
   pio2 = GPIO_FUNC_PIO2,
   gpck = GPIO_FUNC_GPCK,
   xip_cs1 = GPIO_FUNC_XIP_CS1,
   coresight_trace = GPIO_FUNC_CORESIGHT_TRACE,
   usb = GPIO_FUNC_USB,
   uart_aux = GPIO_FUNC_UART_AUX,
   none = GPIO_FUNC_NULL
};
using gpio_function = gpio_function_rp2350;

#endif

enum class gpio_direction : bool
{
   input = false,
   output = true
};

enum class gpio_output : bool
{
   low = 0,
   high = 1
};

template <GpioIndex Index>
   requires valid_gpio_index<Index>
class BasicGpio
{

#if PICOCPP_HAVE_GPIO_COPROCESSOR
   using gpio_coprocessor_type = GpioProcessor::Bit;
#endif

public:
   [[nodiscard]] static consteval auto mask() noexcept { return GpioTraits<Index>::bit_mask; }
   [[nodiscard]] static constexpr auto index() noexcept { return Index; }

   // ------------------------------------------------------------------------------------
   // Function
   // ------------------------------------------------------------------------------------

   [[nodiscard]] static auto get_function() noexcept -> gpio_function
   {
      return static_cast<gpio_function>(
         (io_bank0_hw->io[Index].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
         IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
   }

   static auto set_function(gpio_function function) noexcept -> void
   {
      // Set input enable on, output disable off
      GpioPad<Index>::enable_input();
      GpioPad<Index>::enable_output();
      // Zero all fields apart from fsel; we want this IO to do what the peripheral tells it.
      // This doesn't affect e.g. pullup/pulldown, as these are in pad controls.
      io_bank0_hw->io[Index].ctrl =
         shl(std::to_underlying(function), IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
      // Remove pad isolation now that the correct peripheral is in control of the pad
      GpioPad<Index>::remove_isolation();
   }

   // ------------------------------------------------------------------------------------
   // Direction (Input/Output)
   // ------------------------------------------------------------------------------------

   static auto put_direction(gpio_direction direction) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::put_output_enable(
         to_coprocessor_(Index), std::to_underlying(direction));
#else
      switch (direction)
      {
      case gpio_direction::input:
         return write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
      case gpio_direction::output:
         return write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
      }

#endif
   }

   static auto set_direction_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
#endif
   }

   static auto set_direction_input() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
#endif
   }
   static auto toggle_direction() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_togl, sio_hw->gpio_hi_oe_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Output
   // ------------------------------------------------------------------------------------

   static auto put_output(gpio_output level) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::put_output(to_coprocessor_(Index), std::to_underlying(level));
#else
      switch (level)
      {
      case gpio_output::low:
         return write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
      case gpio_output::high:
         return write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
      }
#endif
   }

   static auto output_high() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
#endif
   }

   static auto output_low() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
#endif
   }

   static auto toggle_output() noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_togl, sio_hw->gpio_hi_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Conditional direction
   // ------------------------------------------------------------------------------------

   static auto set_direction_output_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_enable_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
      }
#endif
   }

   static auto set_direction_input_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_enable_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
      }
#endif
   }
   static auto toggle_direction_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output_enable_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_oe_togl, sio_hw->gpio_hi_oe_togl);
      }
#endif
   }

   // ------------------------------------------------------------------------------------
   // Conditional Output
   // ------------------------------------------------------------------------------------

   static auto output_high_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::set_output_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
      }
#endif
   }

   static auto output_low_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::clear_output_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
      }
#endif
   }

   static auto toggle_output_if(bool cond) noexcept -> void
   {
#if PICOCPP_HAVE_GPIO_COPROCESSOR
      gpio_coprocessor_type::toggle_output_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_togl, sio_hw->gpio_hi_togl);
      }
#endif
   }

   // ------------------------------------------------------------------------------------
   // Reads
   // ------------------------------------------------------------------------------------

   [[nodiscard]] static auto read_input() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_in, sio_hw->gpio_hi_in);
   }

   [[nodiscard]] static auto read_output() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_out, sio_hw->gpio_hi_out);
   }

   [[nodiscard]] static auto read_direction() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_oe, sio_hw->gpio_hi_oe);
   }

   // ------------------------------------------------------------------------------------
   // Pads
   // ------------------------------------------------------------------------------------

private:
   [[nodiscard]] static auto read_registers_(io_ro_32& low_reg, io_ro_32& high_reg) noexcept -> bool
   {
      if constexpr (GpioTraits<Index>::in_low_register)
      {
         return static_cast<bool>(low_reg & GpioTraits<Index>::bit_mask);
      }
      else // in high register
      {
         return static_cast<bool>(high_reg & GpioTraits<Index>::bit_mask);
      }
   }

   static auto write_registers_(io_rw_32& low_reg, io_rw_32& high_reg) noexcept -> void
   {
      if constexpr (GpioTraits<Index>::in_low_register)
      {
         low_reg = GpioTraits<Index>::bit_mask;
      }
      else
      {
         high_reg = GpioTraits<Index>::bit_mask;
      }
   }

   [[nodiscard]] static constexpr auto to_coprocessor_(GpioIndex bit_index) noexcept
      -> std::uint32_t
   {
      return static_cast<std::uint32_t>(bit_index);
   }
};
} // namespace picocpp
