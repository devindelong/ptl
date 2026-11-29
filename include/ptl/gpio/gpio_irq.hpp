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
#include "ptl/gpio/constants.hpp"
#include "ptl/gpio/gpio_enums.hpp"
#include "ptl/gpio/gpio_traits.hpp"
#include "ptl/register/atomic.hpp"
#include "ptl/system.hpp"

#include <hardware/regs/intctrl.h>
#include <hardware/regs/io_bank0.h>
#include <hardware/structs/io_bank0.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace ptl
{

/**
 * @brief GPIO interrupt callback.
 *
 * Called from the IO_IRQ_BANK0 interrupt handler, so it should be short. @p events holds every
 * event that was pending for the GPIO; edge events have already been acknowledged.
 *
 * @param gpio The GPIO number.
 * @param events The events that occurred.
 * @param context The pointer given when the callback was set.
 */
using GpioIrqCallback = void (*)(std::size_t gpio, GpioIrqEvent events, void* context);

/**
 * @brief The one interrupt line every bank 0 GPIO shares (IO_IRQ_BANK0), for ptl::Irq.
 *
 * Its NVIC settings cover all GPIO interrupts on the calling core, not one pin, so
 * Irq<gpio_bank0_irq>::set_priority() sets the priority of every GPIO's callback. ptl's GPIO
 * handler owns the line and installs itself on the first GpioIrq::enable(), so calling
 * Irq<gpio_bank0_irq>::set_handler() asserts.
 */
inline constexpr auto gpio_bank0_irq = static_cast<std::uint32_t>(IO_IRQ_BANK0);

namespace detail
{
/**
 * @brief State and register layout shared by every GpioIrq.
 *
 * Holds the one callback table and the IO_IRQ_BANK0 handler, which must be shared by all
 * GPIOs, and everything that knows how the interrupt registers are laid out. Everything is
 * protected; GpioIrq is the interface.
 */
class GpioIrqBase
{
protected:
   // Interrupt registers per core: INTE, INTF and INTS each have this many.
   static constexpr auto num_registers = std::extent_v<decltype(io_bank0_irq_ctrl_hw_t::inte)>;

   // Each register holds 4 event bits for each of 8 GPIOs.
   static constexpr auto events_per_gpio_shift = 2u;
   static constexpr auto events_per_gpio = 1u << events_per_gpio_shift;
   static constexpr auto gpios_per_register_shift = 3u;
   static constexpr auto gpios_per_register = 1u << gpios_per_register_shift;

   static constexpr auto event_bits = std::uint32_t{std::to_underlying(GpioIrqEvent::all)};

   // The register that holds a GPIO's events.
   [[nodiscard]] static constexpr auto register_index_(std::size_t gpio) noexcept -> std::size_t
   {
      return gpio >> gpios_per_register_shift;
   }

   // The bit position of a GPIO's first event within its register.
   [[nodiscard]] static constexpr auto register_shift_(std::size_t gpio) noexcept -> std::uint32_t
   {
      return (gpio & (gpios_per_register - 1)) << events_per_gpio_shift;
   }

   // Copies the four event bits into all eight GPIO positions of a register.
   [[nodiscard]] static constexpr auto replicate_(GpioIrqEvent events) noexcept -> std::uint32_t
   {
      return std::to_underlying(events) * std::uint32_t{0x1111'1111};
   }

   // A GPIO's events, taken from its register.
   [[nodiscard]] static constexpr auto extract_(std::size_t gpio, std::uint32_t reg) noexcept
      -> GpioIrqEvent
   {
      return static_cast<GpioIrqEvent>(shr(reg, register_shift_(gpio)) & event_bits);
   }

   // The calling core's enable, force and status registers.
   [[nodiscard]] static auto core_irq_ctrl_() noexcept -> io_bank0_irq_ctrl_hw_t&
   {
      return system::current_core() ? io_bank0_hw->proc1_irq_ctrl : io_bank0_hw->proc0_irq_ctrl;
   }

   // No default member initializers: callbacks_{} below zero-initializes every entry, and a
   // nested type with initializers cannot be used there before the class is complete.
   struct entry
   {
      GpioIrqCallback callback;
      void* context;
   };

   // Installs handle_irq_() once and enables IO_IRQ_BANK0 in the calling core's NVIC.
   static auto install_handler_() noexcept -> void;

   // The IO_IRQ_BANK0 handler.
   static auto handle_irq_() noexcept -> void;

   static inline std::array<entry, system::num_bank0_gpios> callbacks_{};
};
} // namespace detail

/**
 * @brief Interrupts for a fixed set of bank 0 GPIOs.
 *
 * All members are static. Every operation applies to all of @p Gpios. Writes are combined at
 * compile time into one write per interrupt register the GPIOs use (8 GPIOs per register).
 * Getters return one value per GPIO, in template-argument order.
 *
 * All GpioIrq types share one callback table and one IO_IRQ_BANK0 handler. The handler is
 * installed, and IO_IRQ_BANK0 is enabled in the calling core's NVIC, the first time enable() or
 * force() is called on that core. The handler claims the whole IO_IRQ_BANK0 line through
 * ptl::Irq, so nothing else can handle GPIO interrupts: not the SDK's gpio_set_irq_callback() or
 * gpio_add_raw_irq_handler(), and not the CYW43 Wi-Fi driver, which uses the latter. In a debug
 * build, installing the handler asserts if the SDK already has one on the line.
 *
 * The interrupt enables are per core: enable() writes the calling core's enable registers, so
 * a GPIO's callback runs on the core that enabled its interrupt. Enable each GPIO's interrupt
 * on one core only. Both cores share the register that acknowledges edge events, so if both
 * enable the same GPIO, whichever handler runs first acknowledges the edge for both.
 *
 * Change a callback only while its interrupts are disabled. The callback and context are
 * stored separately, so changing them while the interrupt can fire may call the new callback
 * with the old context.
 *
 * @tparam Gpios The GPIO numbers. Must contain at least one valid GPIO.
 */
template <std::size_t... Gpios>
   requires(all_valid_gpio_indices<Gpios...> and sizeof...(Gpios) > 0)
class GpioIrq : private detail::GpioIrqBase
{
public:
   /**
    * @brief Gets the number of GPIOs.
    * @return The number of GPIOs.
    */
   [[nodiscard]] static consteval auto size() noexcept -> std::size_t { return sizeof...(Gpios); }

   // ------------------------------------------------------------------------------------
   // Callbacks
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the callback for every GPIO's interrupt.
    *
    * The callback receives the GPIO number, so one function can serve several GPIOs. Set it
    * before enabling the interrupts.
    *
    * @param callback The function to call. A null callback is the same as clear_callback().
    * @param context Passed to the callback unchanged.
    */
   static auto set_callback(GpioIrqCallback callback, void* context = nullptr) noexcept -> void
   {
      ((callbacks_[Gpios] = {callback, context}), ...);
      // Make the entries visible before any interrupt that is enabled after this returns: the
      // table writes finish before the later INTE write that enables it. On Cortex-M this
      // compiles to a DMB (data memory barrier), the same as the SDK's __mem_fence_release().
      std::atomic_thread_fence(std::memory_order_release);
   }

   /**
    * @brief Removes the callback for every GPIO's interrupt.
    *
    * Interrupts that are still enabled are acknowledged, but nothing is called.
    */
   static auto clear_callback() noexcept -> void { set_callback(nullptr); }

   // ------------------------------------------------------------------------------------
   // Enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables interrupt events for every GPIO on the calling core.
    *
    * Acknowledges stale edge events first, so an old edge does not fire immediately.
    *
    * @param events The events to enable. Events that are already enabled stay enabled.
    */
   static auto enable(GpioIrqEvent events) noexcept -> void
   {
      install_handler_();
      for_each_register_(
         [events](std::size_t index, std::uint32_t slots)
         {
            const auto bits = replicate_(events) & slots;
            io_bank0_hw->intr[index] = bits;
            atomic_register_set(core_irq_ctrl_().inte[index], bits);
         });
   }

   /**
    * @brief Disables interrupt events for every GPIO on the calling core.
    * @param events The events to disable. Other events stay enabled.
    */
   static auto disable(GpioIrqEvent events = GpioIrqEvent::all) noexcept -> void
   {
      for_each_register_(
         [events](std::size_t index, std::uint32_t slots)
         { atomic_register_clear(core_irq_ctrl_().inte[index], replicate_(events) & slots); });
   }

   /**
    * @brief Gets the interrupt events enabled for every GPIO on the calling core.
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto enabled_events() noexcept -> std::array<GpioIrqEvent, size()>
   {
      return {extract_(Gpios, core_irq_ctrl_().inte[register_index_(Gpios)])...};
   }

   // ------------------------------------------------------------------------------------
   // Status
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the interrupt events pending for every GPIO on the calling core.
    *
    * These are the events that are both raised and enabled, plus any forced events.
    *
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto pending_events() noexcept -> std::array<GpioIrqEvent, size()>
   {
      return {extract_(Gpios, core_irq_ctrl_().ints[register_index_(Gpios)])...};
   }

   /**
    * @brief Gets the raw interrupt events for every GPIO, whether enabled or not.
    *
    * The raw events are shared by both cores.
    *
    * @return One value per GPIO, in template-argument order.
    */
   [[nodiscard]] static auto raw_events() noexcept -> std::array<GpioIrqEvent, size()>
   {
      return {extract_(Gpios, io_bank0_hw->intr[register_index_(Gpios)])...};
   }

   /**
    * @brief Acknowledges edge events for every GPIO.
    *
    * Level events cannot be acknowledged and are ignored. This is shared by both cores. The
    * interrupt handler already does this before calling the callback; use it when polling
    * pending_events() instead of using a callback.
    *
    * @param events The events to acknowledge.
    */
   static auto acknowledge(GpioIrqEvent events = GpioIrqEvent::edge_any) noexcept -> void
   {
      for_each_register_([events](std::size_t index, std::uint32_t slots)
                         { io_bank0_hw->intr[index] = replicate_(events) & slots; });
   }

   // ------------------------------------------------------------------------------------
   // Force
   // ------------------------------------------------------------------------------------

   /**
    * @brief Forces interrupt events for every GPIO on the calling core.
    *
    * Forced events fire whether or not they are enabled, and cannot be acknowledged. The
    * callback must call unforce(), or the interrupt fires again as soon as it returns. Useful
    * for testing a callback without driving the pin.
    *
    * @param events The events to force.
    */
   static auto force(GpioIrqEvent events) noexcept -> void
   {
      install_handler_();
      for_each_register_(
         [events](std::size_t index, std::uint32_t slots)
         { atomic_register_set(core_irq_ctrl_().intf[index], replicate_(events) & slots); });
   }

   /**
    * @brief Stops forcing interrupt events for every GPIO on the calling core.
    * @param events The events to stop forcing.
    */
   static auto unforce(GpioIrqEvent events = GpioIrqEvent::all) noexcept -> void
   {
      for_each_register_(
         [events](std::size_t index, std::uint32_t slots)
         { atomic_register_clear(core_irq_ctrl_().intf[index], replicate_(events) & slots); });
   }

private:
   // For each interrupt register, the event bits of the GPIOs in that register.
   static constexpr auto slot_masks_ = []
   {
      auto masks = std::array<std::uint32_t, num_registers>{};
      ((masks[register_index_(Gpios)] |= shl(event_bits, register_shift_(Gpios))), ...);
      return masks;
   }();

   // Calls func(index, slots) for each interrupt register the GPIOs use.
   template <typename Func>
   static auto for_each_register_(Func func) noexcept -> void
   {
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
         ((slot_masks_[I] != 0 ? func(I, slot_masks_[I]) : void()), ...);
      }(std::make_index_sequence<num_registers>{});
   }
};

} // namespace ptl
