/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/system.hpp"

#include <cstdint>

#if !PICOCPP_HAVE_GPIO_COPROCESSOR
#   error "GPIO coprocessor requires __ARM_FEATURE_COPROC"
#else
#   include <arm_acle.h>
#endif

namespace picocpp
{

class GpioProcessor
{
public:
   struct Low
   {
      using value_type = std::uint32_t;

      // -------------------------------------------------------------------------------------------
      // LOW - Masked output enable.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites the low output enable register with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO register. Bits with a
       * value of 1 will enable the corresponding output pin, while bits with a value of 0 will
       * disable them.
       *
       * @param value The new value for the register.
       */
      [[gnu::always_inline]]
      static auto put_output_enable(value_type value) noexcept -> void
      {
         // asm("mcr p0, #0, %0, c0, c4" : : "r"(value));
         __arm_mcr(0, 0, value, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      /**
       * @brief Toggles the low output enable register.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's enabled state. Bits
       * with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #1, %0, c0, c4" : : "r"(mask));
         __arm_mcr(0, 1, mask, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      /**
       * @brief Sets bits in the low output enable register.
       *
       * Bits with a value of 1 in the mask will enable the corresponding output pin. Bits with a
       * value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #2, %0, c0, c4" : : "r"(mask));
         __arm_mcr(0, 2, mask, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      /**
       * @brief Clears bits in the low output enable register.
       *
       * Bits with a value of 1 in the mask will disable the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #3, %0, c0, c4" : : "r"(mask));
         __arm_mcr(0, 3, mask, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      // -------------------------------------------------------------------------------------------
      // LOW - Masked write output.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites the low output register with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO register. This will output
       * HIGH on the corresponding pin if the bit is a 1, LOW if the bit is a 0.
       *
       * @param value The new value for the register.
       */
      [[gnu::always_inline]]
      static auto put_output(value_type value) noexcept -> void
      {
         // asm("mcr p0, #0, %0, c0, c0" : : "r"(value));
         __arm_mcr(0, 0, value, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Toggles the low output register.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's output state (HIGH
       * becomes LOW, LOW becomes HIGH). Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #1, %0, c0, c0" : : "r"(mask));
         __arm_mcr(0, 1, mask, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Sets bits in the low output register.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #2, %0, c0, c0" : : "r"(mask));
         __arm_mcr(0, 2, mask, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Clears bits in the low output register.
       *
       * Bits with a value of 1 in the mask will output logic LOW on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #3, %0, c0, c0" : : "r"(mask));
         __arm_mcr(0, 3, mask, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      // -------------------------------------------------------------------------------------------
      // LOW - Read
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Reads the low output register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_output() noexcept -> value_type
      {
         // uint32_t low_register;
         // asm volatile("mrc p0, #0, %0, c0, c0" : "=r"(low_register));
         // return low_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 0, 0);
      }

      /**
       * @brief Reads the low output enable register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_output_enable() noexcept -> value_type
      {
         // value_type low_register;
         // asm volatile("mrc p0, #0, %0, c0, c4" : "=r"(low_register));
         // return low_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 4, 0);
      }

      /**
       * @brief Reads the low input register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_input() noexcept -> value_type
      {
         // uint32_t low_register;
         // asm volatile("mrc p0, #0, %0, c0, c8" : "=r"(low_register));
         // return low_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 8, 0);
      }
   };

   struct High
   {
      using value_type = std::uint32_t;

      // -------------------------------------------------------------------------------------------
      // HIGH - Masked output enable.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites the high output enable register with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO register. Bits with a
       * value of 1 will enable the corresponding output pin, while bits with a value of 0 will
       * disable them.
       *
       * @param value The new value for the register.
       */
      [[gnu::always_inline]]
      static auto put_output_enable(value_type value) noexcept -> void
      {
         // asm("mcr p0, #0, %0, c0, c5" : : "r"(value));
         __arm_mcr(0, 0, value, 0, 5, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      /**
       * @brief Toggles the high output enable register.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's enabled state. Bits
       * with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #1, %0, c0, c5" : : "r"(mask));
         __arm_mcr(0, 1, mask, 0, 5, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Sets bits in the high output enable register.
       *
       * Bits with a value of 1 in the mask will enable the corresponding output pin. Bits with a
       * value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #2, %0, c0, c5" : : "r"(mask));
         __arm_mcr(0, 2, mask, 0, 5, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Clears bits in the high output enable register.
       *
       * Bits with a value of 1 in the mask will disable the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcr p0, #3, %0, c0, c5" : : "r"(mask));
         __arm_mcr(0, 3, mask, 0, 5, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      // -------------------------------------------------------------------------------------------
      // HIGH - Masked write output.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites the high output register with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO register. This will output
       * HIGH on the corresponding pin if the bit is a 1, HIGH if the bit is a 0.
       *
       * @param value The new value for the register.
       */
      [[gnu::always_inline]]
      static auto put_output(value_type value) noexcept -> void
      {
         // asm("mcr p0, #0, %0, c0, c1" : : "r"(value));
         __arm_mcr(0, 0, value, 0, 1, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Toggles the high output register.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's output state (HIGH
       * becomes HIGH, HIGH becomes HIGH). Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output(value_type value) noexcept -> void
      {
         // asm("mcr p0, #1, %0, c0, c1" : : "r"(value));
         __arm_mcr(0, 1, value, 0, 1, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Sets bits in the high output register.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output(value_type value) noexcept -> void
      {
         // asm("mcr p0, #2, %0, c0, c1" : : "r"(value));
         __arm_mcr(0, 2, value, 0, 1, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      /**
       * @brief Clears bits in the high output register.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output(value_type value) noexcept -> void
      {
         // asm("mcr p0, #3, %0, c0, c1" : : "r"(value));
         __arm_mcr(0, 3, value, 0, 1, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      // -------------------------------------------------------------------------------------------
      // HIGH - Read
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Reads the high output register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_output() noexcept -> value_type
      {
         // uint32_t high_register;
         // asm volatile("mrc p0, #0, %0, c0, c1" : "=r"(high_register));
         // return high_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 1, 0);
      }

      /**
       * @brief Reads the high output enable register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_output_enable() noexcept -> value_type
      {
         // value_type high_register;
         // asm volatile("mrc p0, #0, %0, c0, c5" : "=r"(high_register));
         // return high_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 5, 0);
      }

      /**
       * @brief Reads the high input register.
       * @return The state of the register.
       */
      [[gnu::always_inline]]
      static auto read_input() noexcept -> value_type
      {
         // uint32_t high_register;
         // asm volatile("mrc p0, #0, %0, c0, c9" : "=r"(high_register));
         // return low_register;

         // Arguments map to: __arm_mrc(coproc, opc1, CRn, CRm, opc2)
         // Note: The ACLE intrinsic evaluates directly to the returned uint32_t value.
         return __arm_mrc(0, 0, 0, 9, 0);
      }
   };

   struct HighLow
   {
      using value_type = std::uint64_t;

      // -------------------------------------------------------------------------------------------
      // HIGH/LOW - Masked write output enable.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites both high and low output enable registers with a new value.
       *
       * Performs a direct write/assignment over the both 32-bit GPIO registers. Bits with a
       * value of 1 will enable the corresponding output pin, while bits with a value of 0 will
       * disable them.
       *
       * @param value The new value for the registers.
       */
      [[gnu::always_inline]]
      static auto put_output_enable(value_type value) noexcept -> void
      {
         // asm("mcrr p0, #0, %0, %1, c4"
         //     :
         //     : "r"(static_cast<std::uint32_t>(value)), "r"(static_cast<std::uint32_t>(value >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 0, value, 4);
      }

      /**
       * @brief Toggles both high and low output enable registers.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's enabled state. Bits
       * with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #1, %0, %1, c4"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 1, mask, 4);
      }

      /**
       * @brief Sets bits in both high and low output enable registers.
       *
       * Bits with a value of 1 in the mask will enable the corresponding output pin. Bits with a
       * value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #2, %0, %1, c4"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 2, mask, 4);
      }

      /**
       * @brief Clears bits in both high and low output enable registers.
       *
       * Bits with a value of 1 in the mask will disable the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output_enable(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #3, %0, %1, c4"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 3, mask, 4);
      }

      // -------------------------------------------------------------------------------------------
      // HIGH/LOW - Masked write output.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites both high and low output registers with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO registers. This will output
       * HIGH on the corresponding pin if the bit is a 1, HIGH if the bit is a 0.
       *
       * @param value The new value for the registers.
       */
      [[gnu::always_inline]]
      static auto put_output(value_type value) noexcept -> void
      {
         // asm("mcrr p0, #0, %0, %1, c0"
         //     :
         //     : "r"(static_cast<std::uint32_t>(value)), "r"(static_cast<std::uint32_t>(value >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 0, value, 0);
      }

      /**
       * @brief Toggles both high and low output registers.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's output state (HIGH
       * becomes HIGH, HIGH becomes HIGH). Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #1, %0, %1, c0"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 1, mask, 0);
      }

      /**
       * @brief Sets bits in both high and low output registers.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #2, %0, %1, c0"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 2, mask, 0);
      }

      /**
       * @brief Clears bits in both high and low output registers.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output(value_type mask) noexcept -> void
      {
         // asm("mcrr p0, #3, %0, %1, c0"
         //     :
         //     : "r"(static_cast<std::uint32_t>(mask)), "r"(static_cast<std::uint32_t>(mask >>
         //     32)));

         // Maps directly to: mcrr p0, #0, Rt, Rt2, c4
         // Rt handles the lower 32-bits, Rt2 handles the upper 32-bits automatically.
         __arm_mcrr(0, 3, mask, 0);
      }

      // -------------------------------------------------------------------------------------------
      // HIGH/LOW - Register indexed output enable.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites either high or low output enable registers with a new value.
       *
       * Performs a direct write/assignment over the both 32-bit GPIO registers. Bits with a
       * value of 1 will enable the corresponding output pin, while bits with a value of 0 will
       * disable them.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param value The new value for the registers.
       */
      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t reg_index, std::uint32_t value) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #8, %1, %0, c4"
             :
             : "r"(reg_index), "r"(value));
         // clang-format on
      }

      /**
       * @brief Toggles either high or low output enable registers.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's enabled state. Bits
       * with a value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #9, %1, %0, c4"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      /**
       * @brief Sets bits in either high or low output enable registers.
       *
       * Bits with a value of 1 in the mask will enable the corresponding output pin. Bits with a
       * value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #10, %1, %0, c4"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      /**
       * @brief Clears bits in either high or low output enable registers.
       *
       * Bits with a value of 1 in the mask will disable the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #11, %1, %0, c4"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      // -------------------------------------------------------------------------------------------
      // HIGH/LOW - Register indexed output.
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Overwrites either high or low output registers with a new value.
       *
       * Performs a direct write/assignment over the entire 32-bit GPIO registers. This will output
       * HIGH on the corresponding pin if the bit is a 1, HIGH if the bit is a 0.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param value The new value for the registers.
       */
      [[gnu::always_inline]]
      static auto put_output(std::uint32_t reg_index, std::uint32_t value) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #8, %1, %0, c0"
             :
             : "r"(reg_index), "r"(value));
         // clang-format on
      }

      /**
       * @brief Toggles either high or low output registers.
       *
       * Bits with a value of 1 in the mask will invert the corresponding pin's output state (HIGH
       * becomes HIGH, HIGH becomes HIGH). Bits with a value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to toggle.
       */
      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #9, %1, %0, c0"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      /**
       * @brief Sets bits in either high or low output registers.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to set.
       */
      [[gnu::always_inline]]
      static auto set_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #10, %1, %0, c0"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      /**
       * @brief Clears bits in either high or low output registers.
       *
       * Bits with a value of 1 in the mask will output logic HIGH on the corresponding output pin.
       * Bits with a value of 0 are ignored.
       *
       * @param reg_index Register selector - 0 for the low register, 1 for the high register.
       * @param mask Selected bits to clear.
       */
      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t reg_index, std::uint32_t mask) noexcept -> void
      {
         // clang-format off
         asm("mcrr p0, #11, %1, %0, c0"
             :
             : "r"(reg_index), "r"(mask));
         // clang-format on
      }

      // -------------------------------------------------------------------------------------------
      // HIGH/LOW - Read
      // -------------------------------------------------------------------------------------------

      /**
       * @brief Reads both high and low output registers.
       * @return The state of the registers.
       */
      [[gnu::always_inline]] static auto read_output() noexcept -> value_type
      {
         // std::uint32_t high_reg, low_reg;
         // asm volatile("mrrc p0, #0, %0, %1, c0" : "=r"(low_reg), "=r"(high_reg));
         // return (static_cast<value_type>(high_reg) << 32) |
         // static_cast<value_type>(low_reg);

         // Maps directly to: mrrc p0, #0, Rt, Rt2, c0
         // Natively extracts both 32-bit registers and returns a complete 64-bit word.
         return __arm_mrrc(0, 0, 0);
      }

      /**
       * @brief Reads both high and low output enable registers.
       * @return The state of the registers.
       */
      [[gnu::always_inline]] static auto read_output_enable() noexcept -> value_type
      {
         // std::uint32_t high_reg, low_reg;
         // asm volatile("mrrc p0, #0, %0, %1, c4" : "=r"(low_reg), "=r"(high_reg));
         // return (static_cast<value_type>(high_reg) << 32) |
         // static_cast<value_type>(low_reg);

         // Maps directly to: mrrc p0, #0, Rt, Rt2, c0
         // Natively extracts both 32-bit registers and returns a complete 64-bit word.
         return __arm_mrrc(0, 0, 4);
      }

      /**
       * @brief Reads both high and low input registers.
       * @return The state of the registers.
       */
      [[gnu::always_inline]] static auto read_input() noexcept -> value_type
      {
         // std::uint32_t high_reg, low_reg;
         // asm volatile("mrrc p0, #0, %0, %1, c8" : "=r"(low_reg), "=r"(high_reg));
         // return (static_cast<value_type>(high_reg) << 32) |
         // static_cast<value_type>(low_reg);

         // Maps directly to: mrrc p0, #0, Rt, Rt2, c0
         // Natively extracts both 32-bit registers and returns a complete 64-bit word.
         return __arm_mrrc(0, 0, 8);
      }
   };

   struct Bit
   {
      // -------------------------------------------------------------------------------------------
      // Single output enable
      // -------------------------------------------------------------------------------------------

      [[gnu::always_inline]]
      static auto put_output_enable(std::uint32_t bit, bool enabled) noexcept -> void
      {
         // asm("mcrr p0, #4, %0, %1, c4" : : "r"(bit), "r"(enabled));

         // Maps directly to: mcrr p0, #4, Rt, Rt2, c4
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (value).
         __arm_mcrr(0, 4, (std::uint64_t{enabled} << 32) | bit, 4);
      }

      [[gnu::always_inline]]
      static auto toggle_output_enable(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #5, %0, c0, c4" : : "r"(bit));
         __arm_mcr(0, 5, bit, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      [[gnu::always_inline]]
      static auto set_output_enable(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #6, %0, c0, c4" : : "r"(bit));
         __arm_mcr(0, 6, bit, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      [[gnu::always_inline]]
      static auto clear_output_enable(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #7, %0, c0, c4" : : "r"(bit));
         __arm_mcr(0, 7, bit, 0, 4, 0); // coproc, opc1, value, CRn, CRm, opc2
      }

      // -------------------------------------------------------------------------------------------
      // Conditional single output enable.
      // -------------------------------------------------------------------------------------------

      [[gnu::always_inline]]
      static auto toggle_output_enable_if(std::uint32_t bit, bool should_toggle) noexcept -> void
      {
         // asm("mcrr p0, #5, %0, %1, c4" : : "r"(bit), "r"(should_toggle));

         // Maps directly to: mcrr p0, #5, Rt, Rt2, c4
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 5, (std::uint64_t{should_toggle} << 32) | bit, 4);
      }

      [[gnu::always_inline]]
      static auto set_output_enable_if(std::uint32_t bit, bool should_set) noexcept -> void
      {
         // asm("mcrr p0, #6, %0, %1, c4" : : "r"(bit), "r"(should_set));

         // Maps directly to: mcrr p0, #6, Rt, Rt2, c4
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 6, (std::uint64_t{should_set} << 32) | bit, 4);
      }

      [[gnu::always_inline]]
      static auto clear_output_enable_if(std::uint32_t bit, bool should_clear) noexcept -> void
      {
         // asm("mcrr p0, #7, %0, %1, c4" : : "r"(bit), "r"(should_clear));

         // Maps directly to: mcrr p0, #7, Rt, Rt2, c4
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 7, (std::uint64_t{should_clear} << 32) | bit, 4);
      }

      // -------------------------------------------------------------------------------------------
      // Single write instructions
      // -------------------------------------------------------------------------------------------

      [[gnu::always_inline]]
      static auto put_output(std::uint32_t bit, bool level) noexcept -> void
      {
         // asm("mcrr p0, #4, %0, %1, c0" : : "r"(bit), "r"(level));

         // Maps directly to: mcrr p0, #4, Rt, Rt2, c0
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (value).
         __arm_mcrr(0, 4, (std::uint64_t{level} << 32) | bit, 0);
      }

      [[gnu::always_inline]]
      static auto toggle_output(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #5, %0, c0, c0" : : "r"(bit));
         __arm_mcr(0, 5, bit, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      [[gnu::always_inline]]
      static auto set_output(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #6, %0, c0, c0" : : "r"(bit));
         __arm_mcr(0, 6, bit, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      [[gnu::always_inline]]
      static auto clear_output(std::uint32_t bit) noexcept -> void
      {
         // asm("mcr p0, #7, %0, c0, c0" : : "r"(bit));
         __arm_mcr(0, 7, bit, 0, 0, 0); // coproc, opc1, mask, CRn, CRm, opc2
      }

      [[gnu::always_inline]]
      static auto toggle_output_if(std::uint32_t bit, bool should_toggle) noexcept -> void
      {
         // asm("mcrr p0, #5, %0, %1, c0" : : "r"(bit), "r"(should_toggle));

         // Maps directly to: mcrr p0, #5, Rt, Rt2, c0
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 5, (std::uint64_t{should_toggle} << 32) | bit, 0);
      }

      [[gnu::always_inline]]
      static auto set_output_if(std::uint32_t bit, bool should_set) noexcept -> void
      {
         // asm("mcrr p0, #6, %0, %1, c0" : : "r"(bit), "r"(should_set));

         // Maps directly to: mcrr p0, #6, Rt, Rt2, c0
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 6, (std::uint64_t{should_set} << 32) | bit, 0);
      }

      [[gnu::always_inline]]
      static auto clear_output_if(std::uint32_t bit, bool should_clear) noexcept -> void
      {
         // asm("mcrr p0, #7, %0, %1, c0" : : "r"(bit), "r"(should_clear));

         // Maps directly to: mcrr p0, #7, Rt, Rt2, c0
         // Rt gets the low 32 bits (bit index), Rt2 the high 32 bits (condition).
         __arm_mcrr(0, 7, (std::uint64_t{should_clear} << 32) | bit, 0);
      }
   };
};
} // namespace picocpp
