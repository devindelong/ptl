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
#include "ptl/register/atomic.hpp"
#include "ptl/resets/reset_block.hpp"

#include <hardware/structs/resets.h>

#include <array>
#include <cstddef>
#include <utility>

namespace ptl
{

/**
 * @brief Compile-time interface to the RESETS block for a group of hardware blocks.
 *
 * All members are static. Every operation uses one mask for the whole group, so the blocks enter
 * and leave reset together with a single write. Writes to RESET and WDSEL go through the atomic
 * set/clear register aliases, so they are safe to use from both cores and from interrupts.
 *
 * Most peripherals are held in reset after power-on and must be released before their registers
 * can be used:
 *
 * @code
 * using SpiResets = Resets<ResetBlock::spi_0, ResetBlock::dma>;
 *
 * SpiResets::restart(); // start both from a known state
 * @endcode
 *
 * Holding a block that the running program depends on (for example io_bank0, pads_bank0,
 * pll_sys, busctrl or syscfg) in reset can stop the system. The runtime releases those at startup.
 *
 * @tparam Blocks The hardware blocks in the group. Must contain at least one block.
 */
template <ResetBlock... Blocks>
   requires(all_valid_reset_blocks<Blocks...> and sizeof...(Blocks) > 0)
class Resets
{
   // Mask of all the block bits bitwise or'ed together.
   static constexpr auto reset_mask_ = bit_mask<std::uint32_t>(std::to_underlying(Blocks)...);

public:
   // ------------------------------------------------------------------------------------
   // Getters
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the group's bit mask.
    * @return A mask where bit @e n is set for each block @e n in the group.
    */
   [[nodiscard]] static consteval auto mask() noexcept -> std::uint32_t { return reset_mask_; }

   /**
    * @brief Gets the number of blocks in the group.
    * @return The number of blocks.
    */
   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Blocks); }

   /**
    * @brief Gets the blocks in the group.
    * @return The blocks, in template-argument order.
    */
   [[nodiscard]] static consteval auto blocks() noexcept -> std::array<ResetBlock, size()>
   {
      return {Blocks...};
   }

   // ------------------------------------------------------------------------------------
   // Reset control
   // ------------------------------------------------------------------------------------

   /**
    * @brief Holds every block in the group in reset.
    *
    * The blocks stay in reset until release() is called. Their registers return to their reset
    * values and must not be accessed in the meantime.
    */
   static auto hold() noexcept -> void { atomic_register_set(resets_hw->reset, reset_mask_); }

   /**
    * @brief Releases every block in the group from reset without waiting.
    *
    * The blocks are not usable until is_ready() returns true. Use release_blocking() unless there
    * is other work to do while they come out of reset.
    */
   static auto release() noexcept -> void { atomic_register_clear(resets_hw->reset, reset_mask_); }

   /**
    * @brief Releases every block in the group from reset and waits until all of them are ready.
    */
   static auto release_blocking() noexcept -> void
   {
      release();
      wait_until_ready();
   }

   /**
    * @brief Holds every block in the group in reset, then releases them and waits until all of
    * them are ready.
    *
    * This returns the blocks to their power-on state, which is the usual way to start using a
    * peripheral.
    */
   static auto restart() noexcept -> void
   {
      hold();
      release_blocking();
   }

   /**
    * @brief Waits until every block in the group has come out of reset.
    *
    * Never returns if a block in the group is still held in reset.
    */
   static auto wait_until_ready() noexcept -> void
   {
      while (not is_ready())
      {
      }
   }

   // ------------------------------------------------------------------------------------
   // Status
   // ------------------------------------------------------------------------------------

   /**
    * @brief Checks whether every block in the group is held in reset.
    * @return True if the RESET bit of every block is set.
    */
   [[nodiscard]] static auto is_held() noexcept -> bool
   {
      return (resets_hw->reset & reset_mask_) == reset_mask_;
   }

   /**
    * @brief Checks whether every block in the group is out of reset and ready to use.
    * @return True if the RESET_DONE bit of every block is set.
    */
   [[nodiscard]] static auto is_ready() noexcept -> bool
   {
      return (resets_hw->reset_done & reset_mask_) == reset_mask_;
   }

   // ------------------------------------------------------------------------------------
   // Watchdog select
   // ------------------------------------------------------------------------------------

   /**
    * @brief Makes a watchdog timeout reset every block in the group.
    *
    * Off at reset for every block.
    */
   static auto enable_watchdog_reset() noexcept -> void
   {
      atomic_register_set(resets_hw->wdsel, reset_mask_);
   }

   /**
    * @brief Stops a watchdog timeout from resetting the blocks in the group.
    */
   static auto disable_watchdog_reset() noexcept -> void
   {
      atomic_register_clear(resets_hw->wdsel, reset_mask_);
   }

   /**
    * @brief Checks whether a watchdog timeout resets every block in the group.
    * @return True if the WDSEL bit of every block is set.
    */
   [[nodiscard]] static auto watchdog_reset_enabled() noexcept -> bool
   {
      return (resets_hw->wdsel & reset_mask_) == reset_mask_;
   }
};

template <std::size_t Index>
using SpiReset = Resets<SpiResetBlock_v<Index>>;

template <std::size_t Index>
using I2cReset = Resets<I2cResetBlock_v<Index>>;

template <std::size_t Index>
using PioReset = Resets<PioResetBlock_v<Index>>;

template <std::size_t Index>
using UartReset = Resets<UartResetBlock_v<Index>>;

template <std::size_t Index>
using TimerReset = Resets<TimerResetBlock_v<Index>>;

} // namespace ptl
