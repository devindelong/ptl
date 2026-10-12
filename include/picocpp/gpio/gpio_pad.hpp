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
#include "picocpp/gpio/gpio_traits.hpp"
#include "picocpp/register/atomic.hpp"

#include <hardware/structs/pads_bank0.h>

// #include <cstdint>
// #include <utility>

namespace picocpp
{

enum gpio_slew_rate : GpioRegister
{
   slow = 0, ///< Slew rate limiting enabled
   fast = 1  ///< Slew rate limiting disabled
};

enum class gpio_drive_strength : GpioRegister
{
   milliamps_2 = PADS_BANK0_GPIO0_DRIVE_VALUE_2MA,
   milliamps_4 = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA,
   milliamps_8 = PADS_BANK0_GPIO0_DRIVE_VALUE_8MA,
   milliamps_12 = PADS_BANK0_GPIO0_DRIVE_VALUE_12MA,
};

// PUE and PDE are independent bits; setting both gives a bus keeper.
enum class gpio_pull : GpioRegister
{
   none = 0,
   down = PADS_BANK0_GPIO0_PDE_BITS,
   up = PADS_BANK0_GPIO0_PUE_BITS,
   bus_keep = PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS,
};

template <GpioIndex Index>
   requires valid_gpio_index<Index>
class GpioPad
{
public:
   //
   // Input enable
   //

   static auto enable_input() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_IE_BITS);
   }

   static auto disable_input() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_IE_BITS);
   }

   [[nodiscard]] static auto input_enabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_IE_BITS);
   }

   //
   // Output disable (overrides the peripheral's output enable)
   //

   static auto enable_output() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_OD_BITS);
   }

   static auto disable_output() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_OD_BITS);
   }

   [[nodiscard]] static auto output_disabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_OD_BITS);
   }

   //
   // Isolation (latches the pad's current state; resets to isolated on RP2350).
   // RP2040 pads have no isolation control and are never isolated.
   //

#if HAS_PADS_BANK0_ISOLATION
   static auto isolate() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_ISO_BITS);
   }
#endif

   static auto remove_isolation() noexcept -> void
   {
#if HAS_PADS_BANK0_ISOLATION
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_ISO_BITS);
#endif
   }

   [[nodiscard]] static auto is_isolated() noexcept -> bool
   {
#if HAS_PADS_BANK0_ISOLATION
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_ISO_BITS);
#else
      return false;
#endif
   }

   //
   // Pulls
   //

   static auto set_pull(gpio_pull pull) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], std::to_underlying(pull),
         PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS);
   }

   [[nodiscard]] static auto get_pull() noexcept -> gpio_pull
   {
      return static_cast<gpio_pull>(
         pads_bank0_hw->io[Index] & (PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS));
   }

   [[nodiscard]] static auto is_pulled_up() noexcept -> bool
   {
      const auto pull = get_pull();
      return pull == gpio_pull::up || pull == gpio_pull::bus_keep;
   }

   [[nodiscard]] static auto is_pulled_down() noexcept -> bool
   {
      const auto pull = get_pull();
      return pull == gpio_pull::down || pull == gpio_pull::bus_keep;
   }

   //
   // Hysteresis
   //

   static auto enable_input_hysteresis() noexcept -> void
   {
      atomic_register_set(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   static auto disable_input_hysteresis() noexcept -> void
   {
      atomic_register_clear(pads_bank0_hw->io[Index], PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   [[nodiscard]] static auto input_hysteresis_enabled() noexcept -> bool
   {
      return static_cast<bool>(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_SCHMITT_BITS);
   }

   //
   // Slew rate
   //

   static auto set_slew_rate(gpio_slew_rate slew) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], shl(std::to_underlying(slew), PADS_BANK0_GPIO0_SLEWFAST_LSB),
         PADS_BANK0_GPIO0_SLEWFAST_BITS);
   }

   [[nodiscard]] static auto get_slew_rate() noexcept -> gpio_slew_rate
   {
      return static_cast<gpio_slew_rate>(
         shr(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_SLEWFAST_BITS, PADS_BANK0_GPIO0_SLEWFAST_LSB));
   }

   //
   // Drive strength
   //

   static auto set_drive_strength(gpio_drive_strength drive) noexcept -> void
   {
      write_register_masked(
         pads_bank0_hw->io[Index], shl(std::to_underlying(drive), PADS_BANK0_GPIO0_DRIVE_LSB),
         PADS_BANK0_GPIO0_DRIVE_BITS);
   }

   [[nodiscard]] static auto get_drive_strength() noexcept -> gpio_drive_strength
   {
      return static_cast<gpio_drive_strength>(
         shr(pads_bank0_hw->io[Index] & PADS_BANK0_GPIO0_DRIVE_BITS, PADS_BANK0_GPIO0_DRIVE_LSB));
   }
};
} // namespace picocpp
