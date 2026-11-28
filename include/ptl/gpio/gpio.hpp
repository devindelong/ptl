/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/bit.hpp"
#include "ptl/gpio/gpio_enums.hpp"
#include "ptl/gpio/gpio_irq.hpp"
#include "ptl/gpio/gpio_pad.hpp"
#include "ptl/gpio/gpio_traits.hpp"
#include "ptl/system.hpp"

#if PTL_HAVE_GPIO_COPROCESSOR
#   include "ptl/gpio/gpio_coprocessor.hpp"
#endif

#include <hardware/regs/addressmap.h>
#include <hardware/structs/iobank0.h>
#include <hardware/structs/padsbank0.h>
#include <hardware/structs/sio.h>

#include <cstdint>
#include <utility>

namespace ptl
{

/**
 * @brief Compile-time interface to a single bank 0 GPIO.
 *
 * All members are static. The GPIO number is part of the type, so register addresses and masks
 * are resolved at compile time and most operations compile to one or two instructions.
 *
 * Direction and output level use the GPIO coprocessor on RP2350 and the SIO registers on
 * RP2040. They only affect the pin while GpioFunction::sio is selected. The @c *_if functions
 * act only when their condition is true; on RP2350 each is a single branch-free coprocessor
 * instruction.
 *
 * Pad settings (pulls, hysteresis, slew rate, drive strength) are forwarded to GpioPad.
 *
 * @tparam Index The GPIO number.
 */
template <std::size_t Index>
   requires valid_gpio_index<Index>
class Gpio
{

#if PTL_HAVE_GPIO_COPROCESSOR
   using GpioCoprocessorType = GpioProcessor::Bit;
#endif

   using PadType = GpioPad<Index>;
   using IrqType = GpioIrq<Index>;

public:
   /**
    * @brief Gets this GPIO's bit within its 32-bit SIO register.
    * @return The bit mask.
    */
   [[nodiscard]] static consteval auto mask() noexcept { return GpioTraits<Index>::bit_mask; }
   /**
    * @brief Gets the GPIO number.
    * @return The GPIO number.
    */
   [[nodiscard]] static constexpr auto index() noexcept { return Index; }

   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   /**
    * @brief Prepares the pin for use as a software-controlled GPIO.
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
    * @brief Disconnects the pin from all peripherals by selecting GpioFunction::none.
    *
    * Pad settings such as pulls are left unchanged.
    */
   static auto deinit() noexcept -> void { set_function(GpioFunction::none); }

   // ------------------------------------------------------------------------------------
   // Function
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the function currently selected for the pin.
    * @return The selected function.
    */
   [[nodiscard]] static auto get_function() noexcept -> GpioFunction
   {
      return static_cast<GpioFunction>(
         (io_bank0_hw->io[Index].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
         IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB);
   }

   /**
    * @brief Selects which peripheral controls the pin.
    *
    * Enables the pad's input, clears its output-disable override, writes the function to IO_BANK0,
    * then removes pad isolation (RP2350). This matches the SDK's gpio_set_function(). Writing the
    * control register also clears any IO_BANK0 input, output and interrupt overrides. Pulls, drive
    * strength and other pad settings are unchanged.
    *
    * @param function The function to select. Each function is only available on certain pins;
    *                 see the GPIO function table in the datasheet.
    */
   static auto set_function(GpioFunction function) noexcept -> void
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

   /**
    * @brief Sets the pin's direction.
    * @param direction The new direction.
    */
   static auto put_direction(GpioDirection direction) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::put_output_enable(
         to_coprocessor_(Index), std::to_underlying(direction));
#else
      switch (direction)
      {
      case GpioDirection::input:
         return write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
      case GpioDirection::output:
         return write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
      }

#endif
   }

   /**
    * @brief Sets the pin's direction to output.
    */
   static auto set_direction_output() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::set_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
#endif
   }

   /**
    * @brief Sets the pin's direction to input.
    */
   static auto set_direction_input() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::clear_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
#endif
   }
   /**
    * @brief Switches the pin's direction between input and output.
    */
   static auto toggle_direction() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::toggle_output_enable(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_oe_togl, sio_hw->gpio_hi_oe_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Output
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the pin's output level.
    *
    * The level is stored even while the pin is an input, and is driven once it is an output.
    *
    * @param level The new output level.
    */
   static auto put_output(GpioOutput level) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::put_output(to_coprocessor_(Index), std::to_underlying(level));
#else
      switch (level)
      {
      case GpioOutput::low:
         return write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
      case GpioOutput::high:
         return write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
      }
#endif
   }

   /**
    * @brief Sets the pin's output level high.
    */
   static auto output_high() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::set_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
#endif
   }

   /**
    * @brief Sets the pin's output level low.
    */
   static auto output_low() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::clear_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
#endif
   }

   /**
    * @brief Inverts the pin's output level.
    */
   static auto toggle_output() noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::toggle_output(to_coprocessor_(Index));
#else
      write_registers_(sio_hw->gpio_togl, sio_hw->gpio_hi_togl);
#endif
   }

   // ------------------------------------------------------------------------------------
   // Conditional direction
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the pin's direction to output if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto set_direction_output_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::set_output_enable_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_oe_set, sio_hw->gpio_hi_oe_set);
      }
#endif
   }

   /**
    * @brief Sets the pin's direction to input if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto set_direction_input_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::clear_output_enable_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_oe_clr, sio_hw->gpio_hi_oe_clr);
      }
#endif
   }
   /**
    * @brief Switches the pin's direction if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto toggle_direction_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::toggle_output_enable_if(to_coprocessor_(Index), cond);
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

   /**
    * @brief Sets the pin's output level high if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto output_high_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::set_output_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_set, sio_hw->gpio_hi_set);
      }
#endif
   }

   /**
    * @brief Sets the pin's output level low if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto output_low_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::clear_output_if(to_coprocessor_(Index), cond);
#else
      if (cond)
      {
         write_registers_(sio_hw->gpio_clr, sio_hw->gpio_hi_clr);
      }
#endif
   }

   /**
    * @brief Inverts the pin's output level if @p cond is true.
    * @param cond Whether to make the change.
    */
   static auto toggle_output_if(bool cond) noexcept -> void
   {
#if PTL_HAVE_GPIO_COPROCESSOR
      GpioCoprocessorType::toggle_output_if(to_coprocessor_(Index), cond);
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

   /**
    * @brief Reads the level on the pin.
    *
    * Requires the pad's input buffer to be enabled; set_function() and init() enable it.
    *
    * @return True if the pin is high.
    */
   [[nodiscard]] static auto read_input() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_in, sio_hw->gpio_hi_in);
   }

   /**
    * @brief Reads the output level SIO is set to drive.
    *
    * This is the stored output level, not the pin. Use read_input() for the actual pin level.
    *
    * @return True if the output level is high.
    */
   [[nodiscard]] static auto read_output() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_out, sio_hw->gpio_hi_out);
   }

   /**
    * @brief Reads the pin's direction.
    * @return True if the pin is an output, false if it is an input.
    */
   [[nodiscard]] static auto read_direction() noexcept -> bool
   {
      return read_registers_(sio_hw->gpio_oe, sio_hw->gpio_hi_oe);
   }

   // ------------------------------------------------------------------------------------
   // Pads
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the pad's pull resistors.
    * @param pull The pull configuration.
    * @see GpioPad::set_pull
    */
   static auto set_pull(GpioPull pull) noexcept -> void { PadType::set_pull(pull); }

   /**
    * @brief Gets the pad's pull resistor configuration.
    * @return The current pull configuration.
    */
   [[nodiscard]] static auto get_pull() noexcept -> GpioPull { return PadType::get_pull(); }

   /**
    * @brief Checks whether the pull-up is enabled.
    * @return True for GpioPull::up and GpioPull::bus_keep.
    */
   [[nodiscard]] static auto is_pulled_up() noexcept -> bool { return PadType::is_pulled_up(); }

   /**
    * @brief Checks whether the pull-down is enabled.
    * @return True for GpioPull::down and GpioPull::bus_keep.
    */
   [[nodiscard]] static auto is_pulled_down() noexcept -> bool
   {
      return PadType::is_pulled_down();
   }

   /**
    * @brief Enables the input Schmitt trigger.
    * @see GpioPad::enable_input_hysteresis
    */
   static auto enable_input_hysteresis() noexcept -> void { PadType::enable_input_hysteresis(); }

   /**
    * @brief Disables the input Schmitt trigger.
    */
   static auto disable_input_hysteresis() noexcept -> void { PadType::disable_input_hysteresis(); }

   /**
    * @brief Checks whether the input Schmitt trigger is enabled.
    * @return True if enabled.
    */
   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> bool
   {
      return PadType::input_hysteresis_enabled();
   }

   /**
    * @brief Sets the output slew rate.
    * @param slew The slew rate.
    * @see gpio_slew_rate
    */
   static auto set_slew_rate(GpioSlewRate slew) noexcept -> void { PadType::set_slew_rate(slew); }

   /**
    * @brief Gets the output slew rate.
    * @return The current slew rate.
    */
   [[nodiscard]] static auto get_slew_rate() noexcept -> GpioSlewRate
   {
      return PadType::get_slew_rate();
   }

   /**
    * @brief Sets the output drive strength.
    * @param drive The drive strength.
    * @see GpioDriveStrength
    */
   static auto set_drive_strength(GpioDriveStrength drive) noexcept -> void
   {
      PadType::set_drive_strength(drive);
   }

   /**
    * @brief Gets the output drive strength.
    * @return The current drive strength.
    */
   [[nodiscard]] static auto get_drive_strength() noexcept -> GpioDriveStrength
   {
      return PadType::get_drive_strength();
   }

   // ------------------------------------------------------------------------------------
   // Interrupts
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the function called when this pin's interrupt fires.
    *
    * Set the callback before enabling the interrupt, and change it only while the interrupt
    * is disabled.
    *
    * @param callback The function to call, or nullptr to remove it.
    * @param context Passed to the callback unchanged.
    * @see GpioIrq
    */
   static auto set_irq_callback(GpioIrqCallback callback, void* context = nullptr) noexcept
      -> void
   {
      IrqType::set_callback(callback, context);
   }

   /**
    * @brief Removes this pin's interrupt callback.
    *
    * Interrupts that are still enabled are acknowledged but call nothing.
    */
   static auto clear_irq_callback() noexcept -> void { IrqType::clear_callback(); }

   /**
    * @brief Enables interrupt events for this pin on the calling core.
    *
    * The callback runs on the core that enables the interrupt. Stale edge events are
    * acknowledged first. The first call on each core also enables IO_IRQ_BANK0 on that core.
    *
    * @param events The events to enable. Events that are already enabled stay enabled.
    */
   static auto enable_irq(GpioIrqEvent events) noexcept -> void { IrqType::enable(events); }

   /**
    * @brief Disables interrupt events for this pin on the calling core.
    * @param events The events to disable. Other events stay enabled.
    */
   static auto disable_irq(GpioIrqEvent events = GpioIrqEvent::all) noexcept -> void
   {
      IrqType::disable(events);
   }

   /**
    * @brief Gets the interrupt events enabled for this pin on the calling core.
    * @return The enabled events.
    */
   [[nodiscard]] static auto irq_enabled_events() noexcept -> GpioIrqEvent
   {
      return IrqType::enabled_events()[0];
   }

   /**
    * @brief Gets the interrupt events pending for this pin on the calling core.
    * @return The pending events: raised and enabled, plus any forced events.
    */
   [[nodiscard]] static auto pending_irq_events() noexcept -> GpioIrqEvent
   {
      return IrqType::pending_events()[0];
   }

   /**
    * @brief Acknowledges edge events for this pin. Level events are ignored.
    *
    * The interrupt handler already does this before calling the callback. Use it when
    * polling pending_irq_events() instead of using a callback.
    *
    * @param events The events to acknowledge.
    */
   static auto acknowledge_irq(GpioIrqEvent events = GpioIrqEvent::edge_any) noexcept -> void
   {
      IrqType::acknowledge(events);
   }

   /**
    * @brief Forces interrupt events for this pin on the calling core.
    *
    * The interrupt fires without the pin changing. Forced events cannot be acknowledged, so
    * the callback must call unforce_irq(), or the interrupt fires again as soon as it returns.
    * Useful for testing a callback.
    *
    * @param events The events to force.
    */
   static auto force_irq(GpioIrqEvent events) noexcept -> void { IrqType::force(events); }

   /**
    * @brief Stops forcing interrupt events for this pin on the calling core.
    * @param events The events to stop forcing.
    */
   static auto unforce_irq(GpioIrqEvent events = GpioIrqEvent::all) noexcept -> void
   {
      IrqType::unforce(events);
   }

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

   [[nodiscard]] static constexpr auto to_coprocessor_(std::size_t bit_index) noexcept
      -> std::uint32_t
   {
      return static_cast<std::uint32_t>(bit_index);
   }
};

/// Aliases for each GPIO, such as Gpio0 for Gpio<0>.
using Gpio0 = Gpio<0>;
using Gpio1 = Gpio<1>;
using Gpio2 = Gpio<2>;
using Gpio3 = Gpio<3>;
using Gpio4 = Gpio<4>;
using Gpio5 = Gpio<5>;
using Gpio6 = Gpio<6>;
using Gpio7 = Gpio<7>;
using Gpio8 = Gpio<8>;
using Gpio9 = Gpio<9>;
using Gpio10 = Gpio<10>;
using Gpio11 = Gpio<11>;
using Gpio12 = Gpio<12>;
using Gpio13 = Gpio<13>;
using Gpio14 = Gpio<14>;
using Gpio15 = Gpio<15>;
using Gpio16 = Gpio<16>;
using Gpio17 = Gpio<17>;
using Gpio18 = Gpio<18>;
using Gpio19 = Gpio<19>;
using Gpio20 = Gpio<20>;
using Gpio21 = Gpio<21>;
using Gpio22 = Gpio<22>;
using Gpio23 = Gpio<23>;
using Gpio24 = Gpio<24>;
using Gpio25 = Gpio<25>;
using Gpio26 = Gpio<26>;
using Gpio27 = Gpio<27>;
using Gpio28 = Gpio<28>;
using Gpio29 = Gpio<29>;

#if NUM_BANK0_GPIOS > 30
// GPIOs 30-47 exist only on RP2350B.
using Gpio30 = Gpio<30>;
using Gpio31 = Gpio<31>;
using Gpio32 = Gpio<32>;
using Gpio33 = Gpio<33>;
using Gpio34 = Gpio<34>;
using Gpio35 = Gpio<35>;
using Gpio36 = Gpio<36>;
using Gpio37 = Gpio<37>;
using Gpio38 = Gpio<38>;
using Gpio39 = Gpio<39>;
using Gpio40 = Gpio<40>;
using Gpio41 = Gpio<41>;
using Gpio42 = Gpio<42>;
using Gpio43 = Gpio<43>;
using Gpio44 = Gpio<44>;
using Gpio45 = Gpio<45>;
using Gpio46 = Gpio<46>;
using Gpio47 = Gpio<47>;
#endif // NUM_BANK0_GPIOS > 30

} // namespace ptl
