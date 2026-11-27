/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "ptl/gpio/gpio_irq.hpp"
#include "ptl/sections.hpp"

#include <hardware/irq.h>

#include <ranges>
#include <utility>

namespace ptl
{

auto detail::GpioIrqBase::install_handler_() noexcept -> void
{
   // The vector table and shared handler list are common to both cores, so the handler is
   // added once. If both cores make their first enable() at the same moment, it can be added
   // twice; the second copy then finds nothing pending and returns.
   static auto installed = false;
   if (!installed)
   {
      installed = true;
      irq_add_shared_handler(
         IO_IRQ_BANK0, handle_irq_, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
   }

   // The NVIC is per core. irq_set_enabled() clears a pending interrupt before enabling, so
   // only call it when the line is off.
   if (!irq_is_enabled(IO_IRQ_BANK0))
   {
      irq_set_enabled(IO_IRQ_BANK0, true);
   }
}

PTL_TIME_CRITICAL_SECTION(GpioIrqBase, handle_irq)
auto detail::GpioIrqBase::handle_irq_() noexcept -> void
{
   auto& ctrl = core_irq_ctrl_();

   // Each status register covers 8 GPIOs with 4 event bits each (32 bits in total):
   //
   //   bits:  31..28   ...   7..4     3..0
   //   slot:     7     ...      1        0      GPIO = index * 8 + slot
   //
   // and each GPIO's 4 bits are level_low, level_high, edge_fall and edge_rise.
   for (const auto index : std::views::iota(std::size_t{0}, num_registers))
   {
      // This core's pending events for the register's 8 GPIOs: raised and enabled, or forced.
      const auto status = static_cast<std::uint32_t>(ctrl.ints[index]);

      // Check each GPIO in the register, stopping once no events are left above it. This
      // avoids std::countr_zero, which is a library call in flash on RP2040 (no CLZ).
      for (const auto slot : std::views::iota(0u, gpios_per_register))
      {
         // Bit position of this GPIO's first event: slot * 4.
         const auto shift = slot << events_per_gpio_shift;

         // Shifting right drops the GPIOs below this one. If nothing is left, neither this GPIO
         // nor any later one in the register has an event, so stop. When the register is 0 this
         // stops on the first slot.
         if ((status >> shift) == 0)
         {
            break;
         }

         // This GPIO's 4 event bits, moved down to bits 3..0 (the GpioIrqEvent values).
         const auto events = (status >> shift) & event_bits;

         // Nothing for this GPIO, but a later GPIO in the register has events (the break above
         // did not fire), so move on to the next slot.
         if (events == 0)
         {
            continue;
         }

         // Acknowledge edges before calling back, so an edge during the callback fires again.
         // INTR is write-1-to-clear, so write the events back at this GPIO's position. Level
         // bits are read-only and ignored, and forced events stay until they are unforced.
         io_bank0_hw->intr[index] = events << shift;

         // index * 8 + slot.
         const auto gpio = static_cast<std::size_t>((index << gpios_per_register_shift) + slot);

         // The last register can have slots past the chip's last GPIO (for example GPIOs 30 and
         // 31 on RP2040). Those slots never have events, but check before indexing the table.
         if (std::cmp_less(gpio, system::num_bank0_gpios))
         {
            if (const auto entry = callbacks_[gpio]; entry.callback != nullptr)
            {
               entry.callback(gpio, static_cast<GpioIrqEvent>(events), entry.context);
            }
         }
      }
   }
}

} // namespace ptl
