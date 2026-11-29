/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/system.hpp"

#include <hardware/structs/nvic.h>
#include <hardware/structs/scb.h>

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

#ifdef __riscv
#   error "ptl/irq.hpp supports the Arm cores only (RP2040, and RP2350 in Arm mode)"
#endif

// Irq::set_handler() writes the vector table, so it must be the SDK's copy in RAM. With
// PICO_NO_RAM_VECTOR_TABLE the table stays in flash, and the write would fault.
#if PICO_NO_RAM_VECTOR_TABLE
#   error "ptl/irq.hpp needs the vector table in RAM; do not set PICO_NO_RAM_VECTOR_TABLE"
#endif

// The SDK's default handler for every interrupt line, from crt0.S. A vector table entry that
// still points here is unclaimed.
extern "C" void __unhandled_user_irq();

namespace ptl
{

/**
 * @brief An interrupt handler. It runs in handler mode, so it should be short.
 */
using IrqHandler = void (*)();

/**
 * @brief Named interrupt priorities. Lower values are more urgent.
 *
 * These are the 4 levels RP2040 implements (the top 2 bits of the priority byte). RP2350
 * implements 16 levels in steps of 0x10, including these 4; for the levels in between, pass a
 * sublevel or a number to Irq::set_priority() instead.
 */
enum class IrqPriority : std::uint8_t
{
   highest = 0x00, ///< Preempts every other level
   high = 0x40,    ///< Preempts normal and low
   normal = 0x80,  ///< What the SDK gives every interrupt at boot (PICO_DEFAULT_IRQ_PRIORITY)
   low = 0xc0,     ///< The lowest level on RP2040; preempted by every other level
};

/**
 * @brief Checks if an interrupt number exists on this chip.
 * @tparam Number The interrupt number.
 */
template <std::size_t Number>
concept valid_irq = std::cmp_less(Number, system::num_irqs);

/**
 * @brief One interrupt line: its handler in the vector table, and its NVIC settings.
 *
 * All members are static. Each line has one handler. The interrupt numbers are the SDK's
 * (IO_IRQ_BANK0, UART0_IRQ, ...), or a driver's own constant such as Timer0::alarm_irq<0>:
 *
 * @code
 * using UartIrq = ptl::Irq<UART0_IRQ>;
 *
 * UartIrq::set_handler(on_uart);
 * UartIrq::set_priority(ptl::IrqPriority::high);
 * UartIrq::enable();
 * @endcode
 *
 * The handler goes in the vector table in RAM that the SDK's runtime sets up and points VTOR at.
 * Both cores use that table, so a handler set on one core runs on either core. The NVIC is per
 * core: enable(), disable(), the pending bits and the priority apply to the calling core only,
 * and the handler runs on each core that enabled the interrupt.
 *
 * For most lines, enable the interrupt on one core only. A peripheral's interrupt reaches both
 * cores' NVICs, so enabling it on both runs the handler on both, and the two race. The exceptions
 * are the core-local lines, where each core gets its own interrupt under the same number:
 *
 *   - the GPIO interrupts (IO_IRQ_BANK0 and IO_IRQ_QSPI, and their _NS copies on RP2350), whose
 *     per-core enables are in IO_BANK0 (see GpioIrq);
 *   - on RP2350, the SIO FIFO, doorbell and RISC-V timer interrupts (SIO_IRQ_FIFO, SIO_IRQ_BELL,
 *     SIO_IRQ_MTIMECMP). RP2040 instead has a separate FIFO line per core, SIO_IRQ_PROC0 and
 *     SIO_IRQ_PROC1;
 *   - the spare IRQs. No hardware drives them (RP2040 datasheet 2.3.2, RP2350 datasheet 3.2), so
 *     they only fire from set_pending(), which each core does in its own NVIC.
 *
 * For those, install the handler once, enable the line on each core that uses it, and check
 * system::current_core() in the handler if the cores need to do different things.
 *
 * The SDK installs handlers of its own on some lines: USB stdio uses USBCTRL_IRQ and a spare
 * IRQ, and the SDK's default alarm pool uses TIMER0's alarm 3. set_handler() asserts that the
 * line is unclaimed, so a clash shows up in a debug build instead of replacing the SDK's handler.
 *
 * Interrupt numbers
 * -----------------
 * The vector table holds the core's 16 exceptions first (the initial stack pointer, Reset, NMI,
 * HardFault, ..., SVCall, PendSV, SysTick), then one entry per interrupt: interrupt N is entry
 * 16 + N. The names are the SDK's, from hardware/regs/intctrl.h. "-" means the chip has no such
 * line; _NS lines are the Non-secure copies, for code running in the Arm Non-secure state.
 *
 *   Source           RP2040 (32 lines)        RP2350 (52 lines)                ptl constant
 *   Timer alarms     0-3   TIMER_IRQ_0..3     0-3   TIMER0_IRQ_0..3            Timer0::alarm_irq
 *                    -                        4-7   TIMER1_IRQ_0..3            Timer1::alarm_irq
 *   PWM wrap         4     PWM_IRQ_WRAP       8-9   PWM_IRQ_WRAP_0..1
 *   USB              5     USBCTRL_IRQ        14    USBCTRL_IRQ
 *   XIP SSI          6     XIP_IRQ            -
 *   PIO              7-10  PIO0_IRQ_0..       15-20 PIO0_IRQ_0..PIO2_IRQ_1
 *                          PIO1_IRQ_1
 *   DMA              11-12 DMA_IRQ_0..1       10-13 DMA_IRQ_0..3
 *   GPIO bank 0      13    IO_IRQ_BANK0       21    IO_IRQ_BANK0 (22 _NS)      gpio_bank0_irq
 *   QSPI GPIOs       14    IO_IRQ_QSPI        23    IO_IRQ_QSPI (24 _NS)
 *   SIO FIFO         15-16 SIO_IRQ_PROC0..1   25    SIO_IRQ_FIFO (27 _NS)
 *   SIO doorbell     -                        26    SIO_IRQ_BELL (28 _NS)
 *   RISC-V timer     -                        29    SIO_IRQ_MTIMECMP
 *   Clocks (resus)   17    CLOCKS_IRQ         30    CLOCKS_IRQ
 *   SPI              18-19 SPI0_IRQ, SPI1_IRQ 31-32 SPI0_IRQ, SPI1_IRQ         Spi<N>::irq
 *   UART             20-21 UART0/1_IRQ        33-34 UART0/1_IRQ                Uart<N>::irq
 *   ADC FIFO         22    ADC_IRQ_FIFO       35    ADC_IRQ_FIFO               Adc::irq
 *   I2C              23-24 I2C0/1_IRQ         36-37 I2C0/1_IRQ                 I2c<N>::irq
 *   RTC              25    RTC_IRQ            -
 *   OTP              -                        38    OTP_IRQ
 *   TRNG             -                        39    TRNG_IRQ
 *   Cross-trigger    -                        40-41 PROC0/1_IRQ_CTI
 *   PLLs             -                        42-43 PLL_SYS_IRQ, PLL_USB_IRQ
 *   POWMAN           -                        44-45 POWMAN_IRQ_POW, _TIMER
 *   Spare            26-31 SPARE_IRQ_0..5     46-51 SPARE_IRQ_0..5
 *
 * The watchdog has no interrupt on either chip. The GPIO, SIO and spare lines are core-local;
 * see the per-core notes above. On RP2040, XIP_IRQ comes from the SSI that talks to the flash,
 * not the XIP cache. The SDK uses USBCTRL_IRQ and a spare IRQ for USB stdio, and TIMER0's alarm
 * 3 (TIMER_IRQ_3 on RP2040) for its default alarm pool.
 *
 * @tparam Number The interrupt number, in the range [0, system::num_irqs).
 */
template <std::size_t Number>
   requires valid_irq<Number>
class Irq
{
   // The NVIC enable and pending registers hold one bit per interrupt, 32 per register.
   static constexpr auto register_index_ = Number / 32;
   static constexpr auto bit_ = std::uint32_t{1} << (Number % 32);

   // The priority registers hold one byte per interrupt, 4 per register.
   static constexpr auto priority_index_ = Number / 4;
   static constexpr auto priority_shift_ = 8 * (Number % 4);

   // The first 16 vector table entries are the core's exceptions; the interrupts follow.
   static constexpr auto vector_index_ = 16 + Number;

public:
   /// The interrupt number.
   static constexpr auto number = Number;

   // ------------------------------------------------------------------------------------
   // Handler
   // ------------------------------------------------------------------------------------

   /**
    * @brief Installs the line's handler.
    *
    * The line must be unclaimed, or already have this handler, so calling this again with the
    * same handler (for example from the other core) does nothing. Install the handler before
    * enabling the interrupt.
    *
    * @param handler The function to call when the interrupt fires.
    */
   static auto set_handler(IrqHandler handler) noexcept -> void
   {
      assert(handler != nullptr);
      assert(handler_() == &__unhandled_user_irq or handler_() == handler);
      write_handler_(handler);
   }

   /**
    * @brief Gives the line back to the SDK's default handler. Disable the interrupt first.
    */
   static auto remove_handler() noexcept -> void { write_handler_(&__unhandled_user_irq); }

   /**
    * @brief Gets the line's handler.
    * @return The handler, or nullptr if the line is unclaimed.
    */
   [[nodiscard]] static auto handler() noexcept -> IrqHandler
   {
      const auto current = handler_();
      return current == &__unhandled_user_irq ? nullptr : current;
   }

   // ------------------------------------------------------------------------------------
   // NVIC (calling core only)
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the interrupt. If it is already pending, the handler runs straight away.
    */
   static auto enable() noexcept -> void { enable_register_() = bit_; }

   /**
    * @brief Disables the interrupt. It can still become pending while disabled.
    */
   static auto disable() noexcept -> void { clear_enable_register_() = bit_; }

   /**
    * @brief Checks if the interrupt is enabled.
    * @return True if enabled.
    */
   [[nodiscard]] static auto enabled() noexcept -> bool
   {
      return static_cast<bool>(enable_register_() & bit_);
   }

   /**
    * @brief Makes the interrupt pending, as if the peripheral had raised it.
    */
   static auto set_pending() noexcept -> void { pending_register_() = bit_; }

   /**
    * @brief Clears the interrupt's pending state.
    *
    * A peripheral that still holds its interrupt line high makes it pending again; clear the
    * cause in the peripheral first.
    */
   static auto clear_pending() noexcept -> void { clear_pending_register_() = bit_; }

   /**
    * @brief Checks if the interrupt is pending.
    * @return True if pending.
    */
   [[nodiscard]] static auto pending() noexcept -> bool
   {
      return static_cast<bool>(pending_register_() & bit_);
   }

   /**
    * @brief Sets the interrupt's priority. Lower values are more urgent.
    *
    * Only the top bits are implemented: 2 on RP2040 (0x00, 0x40, 0x80, 0xc0) and 4 on RP2350
    * (steps of 0x10). The rest are ignored.
    *
    * The priority registers only accept 32-bit writes, so this reads and writes back the
    * priorities of 3 other interrupts. Do not set priorities from a handler that could interrupt
    * another call to set_priority() on the same core.
    *
    * @param priority The priority, 0 (most urgent) to 255.
    */
   static auto set_priority(std::uint8_t priority) noexcept -> void
   {
      auto& reg = nvic_hw->ipr[priority_index_];
      reg = (reg & ~(std::uint32_t{0xff} << priority_shift_)) |
            (std::uint32_t{priority} << priority_shift_);
   }

   /**
    * @brief Sets the interrupt's priority to one of the named levels.
    * @param priority The priority.
    */
   static auto set_priority(IrqPriority priority) noexcept -> void
   {
      set_priority(std::to_underlying(priority));
   }

#if !PICO_RP2040
   /**
    * @brief Sets the interrupt's priority to a step within one of the named levels (RP2350 only).
    *
    * RP2350 has 4 steps (0x10 apart) within each named level. As with the priority values, a
    * lower sublevel is more urgent:
    *
    *   sublevel 0  the named level itself, the most urgent step (high, 0 is 0x40)
    *   sublevel 1  one step less urgent                         (high, 1 is 0x50)
    *   sublevel 2  two steps less urgent                        (high, 2 is 0x60)
    *   sublevel 3  the least urgent step, still more urgent than the next named level
    *               (high, 3 is 0x70, above normal at 0x80)
    *
    * These are full priority levels, not Arm's "subpriority": an interrupt at a lower sublevel
    * preempts a handler running at a higher one, even within the same named level.
    *
    * @param priority The named level.
    * @param sublevel The step within it, in the range [0, 3].
    */
   static auto set_priority(IrqPriority priority, std::uint8_t sublevel) noexcept -> void
   {
      assert(sublevel < 4);
      set_priority(static_cast<std::uint8_t>(std::to_underlying(priority) + (sublevel << 4)));
   }
#endif

   /**
    * @brief Gets the interrupt's priority.
    * @return The priority, with the unimplemented low bits read as 0.
    */
   [[nodiscard]] static auto priority() noexcept -> std::uint8_t
   {
      return static_cast<std::uint8_t>(nvic_hw->ipr[priority_index_] >> priority_shift_);
   }

private:
   [[nodiscard]] static auto vector_table_() noexcept -> IrqHandler*
   {
      return reinterpret_cast<IrqHandler*>(static_cast<std::uintptr_t>(scb_hw->vtor));
   }

   [[nodiscard]] static auto handler_() noexcept -> IrqHandler
   {
      return vector_table_()[vector_index_];
   }

   static auto write_handler_(IrqHandler handler) noexcept -> void
   {
      vector_table_()[vector_index_] = handler;
      // Finish the table write before anything after it, such as enabling the interrupt. On
      // Cortex-M this compiles to a DMB (data memory barrier).
      std::atomic_thread_fence(std::memory_order_release);
   }

   // RP2040's NVIC has one register of each kind; RP2350's has an array of them.
#if PICO_RP2040
   [[nodiscard]] static auto enable_register_() noexcept -> io_rw_32& { return nvic_hw->iser; }
   [[nodiscard]] static auto clear_enable_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->icer;
   }
   [[nodiscard]] static auto pending_register_() noexcept -> io_rw_32& { return nvic_hw->ispr; }
   [[nodiscard]] static auto clear_pending_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->icpr;
   }
#else
   [[nodiscard]] static auto enable_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->iser[register_index_];
   }
   [[nodiscard]] static auto clear_enable_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->icer[register_index_];
   }
   [[nodiscard]] static auto pending_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->ispr[register_index_];
   }
   [[nodiscard]] static auto clear_pending_register_() noexcept -> io_rw_32&
   {
      return nvic_hw->icpr[register_index_];
   }
#endif
};

} // namespace ptl
