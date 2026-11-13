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
#include "ptl/gpio/gpio_traits.hpp"
#include "ptl/register/atomic.hpp"

#include <hardware/structs/pads_bank0.h>

#include <cstdint>

namespace ptl
{

/**
 * @brief Output slew rate of a GPIO pad.
 *
 * Slow edges reduce ringing, EMI and ground bounce. Fast edges are needed for high-frequency
 * signals. Both chips reset to @c slow.
 */
enum GpioSlewRate : std::uint32_t
{
   slow = 0, ///< Slew rate limiting enabled
   fast = 1  ///< Slew rate limiting disabled
};

/**
 * @brief Output drive strength of a GPIO pad.
 *
 * The nominal current the output can source or sink while holding a valid logic level. Higher
 * settings give faster edges into a capacitive load, at the cost of more current and noise.
 * Both chips reset to @c milliamps_4.
 */
enum class GpioDriveStrength : std::uint32_t
{
   milliamps_2 = PADS_BANK0_GPIO0_DRIVE_VALUE_2MA,   ///< 2 mA
   milliamps_4 = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA,   ///< 4 mA
   milliamps_8 = PADS_BANK0_GPIO0_DRIVE_VALUE_8MA,   ///< 8 mA
   milliamps_12 = PADS_BANK0_GPIO0_DRIVE_VALUE_12MA, ///< 12 mA
};

/**
 * @brief Internal pull resistor configuration of a GPIO pad.
 *
 * The values are the pad register's PUE and PDE bits. They are independent, and enabling both
 * gives a bus keeper. Both chips reset to @c down.
 */
enum class GpioPull : std::uint32_t
{
   none = 0,                         ///< No pull; an undriven pin floats
   down = PADS_BANK0_GPIO0_PDE_BITS, ///< Pull-down to ground
   up = PADS_BANK0_GPIO0_PUE_BITS,   ///< Pull-up to IOVDD
   bus_keep = PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS, ///< Weakly hold the last level
};

template <std::size_t Index>
   requires valid_gpio_index<Index>
/**
 * @brief Electrical settings of a single bank 0 GPIO pad.
 *
 * Wraps the pin's PADS_BANK0 register: input enable, output disable, isolation (RP2350 only),
 * pull resistors, Schmitt trigger, slew rate and drive strength. These are separate from the
 * pin's function and direction, and are kept when the function changes.
 *
 * Single-bit settings are written atomically through the set/clear register aliases. Pull,
 * slew rate and drive strength read the register and then write the changed bits, so a change
 * to the same field from the other core or an interrupt in between can be lost.
 *
 * @tparam Index The GPIO number.
 */
class GpioPad
{
public:
   // ----------------------------------------------------------------------------------------------
   // Input enable
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Enables the pad's input buffer, so SIO and peripherals see the pin level.
    *
    * Leave this on for any pin that is read, including outputs whose level is read back (for
    * example I2C lines). On at reset on RP2040, off at reset on RP2350.
    */
   static auto enable_input() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_IE_BITS);
   }

   /**
    * @brief Disables the pad's input buffer, so the chip no longer sees the pin level.
    *
    * Use this for analog (ADC) pins and for unused or floating pins, where a digital input buffer
    * at an in-between voltage wastes current.
    */
   static auto disable_input() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_IE_BITS);
   }

   /**
    * @brief Checks whether the pad's input buffer is enabled.
    * @return True if the input buffer is enabled.
    */
   [[nodiscard]] static auto input_enabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_IE_BITS);
   }

   // ----------------------------------------------------------------------------------------------
   // Output disable (overrides the peripheral's output enable)
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Allows the pin to be driven by clearing the pad's output-disable override.
    *
    * This does not turn the output on. The pin drives only when SIO or the selected peripheral
    * also enables its output.
    */
   static auto enable_output() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_OD_BITS);
   }

   /**
    * @brief Forces the pad's output driver off, whatever SIO or the peripheral requests.
    */
   static auto disable_output() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_OD_BITS);
   }

   /**
    * @brief Checks whether the pad's output-disable override is set.
    * @return True if the output driver is forced off.
    */
   [[nodiscard]] static auto output_disabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_OD_BITS);
   }

   //
   // Isolation (latches the pad's current state; resets to isolated on RP2350).
   // RP2040 pads have no isolation control and are never isolated.
   //

#if HAS_PADS_BANK0_ISOLATION
   /**
    * @brief Isolates the pad, latching its current state (RP2350 only).
    *
    * While isolated, the pad holds its current state and ignores changes from the chip. This is
    * used to keep pins stable through low-power states. Pads are isolated at reset. Not available
    * on RP2040, which has no isolation control.
    */
   static auto isolate() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_ISO_BITS);
   }
#endif

   /**
    * @brief Removes pad isolation so the pad follows the chip again.
    *
    * Needed on RP2350 before a pin works, since pads are isolated at reset. set_function() in
    * BasicGpio and GpioGroup does this. Does nothing on RP2040.
    */
   static auto remove_isolation() noexcept -> void
   {
#if HAS_PADS_BANK0_ISOLATION
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_ISO_BITS);
#endif
   }

   /**
    * @brief Checks whether the pad is isolated.
    * @return True if isolated. Always false on RP2040.
    */
   [[nodiscard]] static auto is_isolated() noexcept -> bool
   {
#if HAS_PADS_BANK0_ISOLATION
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_ISO_BITS);
#else
      return false;
#endif
   }

   // ----------------------------------------------------------------------------------------------
   // Pulls
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Sets the pad's pull resistors.
    * @param pull The pull configuration.
    */
   static auto set_pull(GpioPull pull) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], std::to_underlying(pull),
         PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS);
   }

   /**
    * @brief Gets the pad's pull resistor configuration.
    * @return The current pull configuration.
    */
   [[nodiscard]] static auto get_pull() noexcept -> GpioPull
   {
      return static_cast<GpioPull>(
         pads_bank0_hw->io[Index] & (PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS));
   }

   /**
    * @brief Checks whether the pull-up is enabled.
    * @return True for GpioPull::up and GpioPull::bus_keep.
    */
   [[nodiscard]] static auto is_pulled_up() noexcept -> bool
   {
      const auto pull = get_pull();
      return pull == GpioPull::up || pull == GpioPull::bus_keep;
   }

   /**
    * @brief Checks whether the pull-down is enabled.
    * @return True for GpioPull::down and GpioPull::bus_keep.
    */
   [[nodiscard]] static auto is_pulled_down() noexcept -> bool
   {
      const auto pull = get_pull();
      return pull == GpioPull::down || pull == GpioPull::bus_keep;
   }

   // ----------------------------------------------------------------------------------------------
   // Hysteresis
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Enables the input Schmitt trigger.
    *
    * Hysteresis gives the input separate rising and falling thresholds, so a slow or noisy edge
    * produces one clean transition instead of several. On at reset on both chips.
    */
   static auto enable_input_hysteresis() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   /**
    * @brief Disables the input Schmitt trigger.
    */
   static auto disable_input_hysteresis() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   /**
    * @brief Checks whether the input Schmitt trigger is enabled.
    * @return True if enabled.
    */
   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   // ----------------------------------------------------------------------------------------------
   // Slew rate
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Sets the output slew rate.
    * @param slew The slew rate.
    */
   static auto set_slew_rate(GpioSlewRate slew) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], shl(std::to_underlying(slew), PADS_BANK0_GPIO0_SLEWFAST_LSB),
         PADS_BANK0_GPIO0_SLEWFAST_BITS);
   }

   /**
    * @brief Gets the output slew rate.
    * @return The current slew rate.
    */
   [[nodiscard]] static auto get_slew_rate() noexcept -> GpioSlewRate
   {
      return static_cast<GpioSlewRate>(shr(
         pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_SLEWFAST_BITS, PADS_BANK0_GPIO0_SLEWFAST_LSB));
   }

   // ----------------------------------------------------------------------------------------------
   // Drive strength
   // ----------------------------------------------------------------------------------------------

   /**
    * @brief Sets the output drive strength.
    * @param drive The drive strength.
    */
   static auto set_drive_strength(GpioDriveStrength drive) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], shl(std::to_underlying(drive), PADS_BANK0_GPIO0_DRIVE_LSB),
         PADS_BANK0_GPIO0_DRIVE_BITS);
   }

   /**
    * @brief Gets the output drive strength.
    * @return The current drive strength.
    */
   [[nodiscard]] static auto get_drive_strength() noexcept -> GpioDriveStrength
   {
      return static_cast<GpioDriveStrength>(
         shr(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_DRIVE_BITS, PADS_BANK0_GPIO0_DRIVE_LSB));
   }
};

} // namespace ptl
