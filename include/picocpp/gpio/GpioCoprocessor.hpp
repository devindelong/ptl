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
#include "picocpp/system.hpp"

#include <hardware/gpio.h>

#include <array>
#include <bitset>
#include <concepts>
#include <cstdint>
#include <functional>
#include <utility>

#include <arm_acle.h>

namespace picocpp
{

class GpioCoprocessor
{
public:
   struct Low
   {
      //
      // Masked output enable.
      //

      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #0, %0, c0, c4" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #1, %0, c0, c4" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #2, %0, c0, c4" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #3, %0, c0, c4" : : "r"(mask));
      }

      //
      // Masked write output.
      //

      [[gnu::always_inline]]
      static auto put_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #0, %0, c0, c0" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #1, %0, c0, c0" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto set_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #2, %0, c0, c0" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #3, %0, c0, c0" : : "r"(value));
      }
   };

   struct High
   {

      //
      // Masked output enable.
      //

      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #0, %0, c0, c5" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #1, %0, c0, c5" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #2, %0, c0, c5" : : "r"(mask));
      }

      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint32_t mask) noexcept -> void
      {
         __asm__("mcr p0, #3, %0, c0, c5" : : "r"(mask));
      }

      //
      // Masked write output.
      //

      [[gnu::always_inline]]
      static auto put_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #0, %0, c0, c1" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #1, %0, c0, c1" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto set_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #2, %0, c0, c1" : : "r"(value));
      }

      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t value) noexcept -> void
      {
         __asm__("mcr p0, #3, %0, c0, c1" : : "r"(value));
      }
   };

   struct HighLow
   {

      //
      // Masked write output.
      //

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_oe    = x & 0xffffffff;
      // - sio_hw->gpio_hi_oe = x >> 32;
      [[gnu::always_inline]]
      static auto put_output_enable(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #0, %0, %1, c4"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_oe_togl    = x & 0xffffffff;
      // - sio_hw->gpio_hi_oe_togl = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #1, %0, %1, c4"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_oe_set    = x & 0xffffffff;
      // - sio_hw->gpio_hi_oe_set = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto set_output_enable(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #2, %0, %1, c4"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_oe_clr    = x & 0xffffffff;
      // - sio_hw->gpio_hi_oe_clr = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #3, %0, %1, c4"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      //
      // Masked write output.
      //

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_out    = x & 0xffffffff;
      // - sio_hw->gpio_hi_out = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto put_output(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #0, %0, %1, c0"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_togl    = x & 0xffffffff;
      // - sio_hw->gpio_hi_togl = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto toggle_output(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #1, %0, %1, c0"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_set    = x & 0xffffffff;
      // - sio_hw->gpio_hi_set = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto set_output(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #2, %0, %1, c0"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      // Equivalent to these two operations performed on the same cycle:
      // - sio_hw->gpio_clr    = x & 0xffffffff;
      // - sio_hw->gpio_hi_clr = static_cast<std::uint32_t>(x >> 32);
      [[gnu::always_inline]]
      static auto clear_output(std::uint64_t x) noexcept -> void
      {
         __asm__("mcrr p0, #3, %0, %1, c0"
                 :
                 : "r"(static_cast<std::uint32_t>(x)), "r"(static_cast<std::uint32_t>(x >> 32)));
      }

      //
      // Register indexed output enable.
      //

      // Write to a selected GPIO output enable register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_oe_put(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_oe_put(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t reg_index, std::uint32_t val) noexcept -> void
      {
         __asm__("mcrr p0, #8, %1, %0, c4" : : "r"(reg_index), "r"(val));
      }

      // Toggle bits in a selected GPIO output enable register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_oe_xor(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_oe_xor(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #9, %1, %0, c4" : : "r"(reg_index), "r"(mask));
      }

      // Set bits in a selected GPIO output enable register (set to output). Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_oe_set(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_oe_set(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #10, %1, %0, c4" : : "r"(reg_index), "r"(mask));
      }

      // Clear bits in a selected GPIO output enable register (set to input). Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_oe_clr(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_oe_clr(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #11, %1, %0, c4" : : "r"(reg_index), "r"(mask));
      }

      //
      // Register indexed output.
      //

      // Write to a selected GPIO output register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_out_put(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_out_put(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto put_output(std::uint32_t reg_index, std::uint32_t val) noexcept -> void
      {
         __asm__("mcrr p0, #8, %1, %0, c0" : : "r"(reg_index), "r"(val));
      }

      // Toggle bits in a selected GPIO output register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_out_xor(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_out_xor(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #9, %1, %0, c0" : : "r"(reg_index), "r"(mask));
      }

      // Set bits in a selected GPIO output register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_out_set(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_out_set(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto set_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #10, %1, %0, c0" : : "r"(reg_index), "r"(mask));
      }

      // Clear bits in a selected GPIO output register. Equivalent to:
      //
      //     if (reg_index == 0) {
      //         gpioc_lo_out_clr(val);
      //     } else if (reg_index == 1) {
      //         gpioc_hi_out_clr(val);
      //     } else {
      //         // undefined
      //     }
      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         __asm__("mcrr p0, #11, %1, %0, c0" : : "r"(reg_index), "r"(mask));
      }
   };

   struct Bit
   {
      //
      // Single output enable
      //

      // Enables output.
      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t bit, bool enabled) noexcept -> void
      {
         __asm__("mcrr p0, #4, %0, %1, c4" : : "r"(bit), "r"(enabled));
      }

      // Toggle output enable.
      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #5, %0, c0, c4" : : "r"(bit));
      }

      // Set output enable.
      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #6, %0, c0, c4" : : "r"(bit));
      }

      // Clear output enable.
      [[gnu::always_inline]]
      static auto cear_output_enable(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #7, %0, c0, c4" : : "r"(bit));
      }

      //
      // Conditional single output enable.
      //

      [[gnu::always_inline]]
      static auto toggle_output_enable_if(std::uint32_t bit, bool should_toggle) noexcept -> void
      {
         __asm__("mcrr p0, #5, %0, %1, c4" : : "r"(bit), "r"(should_toggle));
      }

      [[gnu::always_inline]]
      static auto set_output_enable_if(std::uint32_t bit, bool should_set) noexcept -> void
      {
         __asm__("mcrr p0, #6, %0, %1, c4" : : "r"(bit), "r"(should_set));
      }

      [[gnu::always_inline]]
      static auto clear_output_enable_if(std::uint32_t bit, bool should_clear) noexcept -> void
      {
         __asm__("mcrr p0, #7, %0, %1, c4" : : "r"(bit), "r"(should_clear));
      }

      //
      // Single write instructions
      //

      // Sets logic output.
      [[gnu::always_inline]]
      static auto put_output(std::uint32_t bit, bool level) noexcept -> void
      {
         __asm__("mcrr p0, #4, %0, %1, c0" : : "r"(bit), "r"(level));
      }

      // Toggle bit output.
      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #5, %0, c0, c0" : : "r"(bit));
      }

      // Sets logic output to high.
      [[gnu::always_inline]]
      static auto set_output(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #6, %0, c0, c0" : : "r"(bit));
      }

      // Sets logic output to low.
      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t bit) noexcept -> void
      {
         __asm__("mcr p0, #7, %0, c0, c0" : : "r"(bit));
      }

      // Conditionally toggle an output bit.
      [[gnu::always_inline]]
      static auto toggle_output_if(std::uint32_t bit, bool should_toggle) noexcept -> void
      {
         __asm__("mcrr p0, #5, %0, %1, c0" : : "r"(bit), "r"(should_toggle));
      }

      // Conditionally set an output bit to high.
      [[gnu::always_inline]]
      static auto set_output_if(std::uint32_t bit, bool should_set) noexcept -> void
      {
         __asm__("mcrr p0, #6, %0, %1, c0" : : "r"(bit), "r"(should_set));
      }

      // Conditionally set an output bit to low.
      [[gnu::always_inline]]
      static auto clear_output_if(std::uint32_t bit, bool should_clear) noexcept -> void
      {
         __asm__("mcrr p0, #7, %0, %1, c0" : : "r"(bit), "r"(should_clear));
      }
   };
};
} // namespace picocpp
