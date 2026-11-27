/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

/**
 * @file
 * @brief Attributes that place a function or variable in a particular linker section.
 *
 * Each macro expands to a [[gnu::section]] attribute naming one of the sections that the
 * pico-sdk's linker scripts (memmap_*.ld, for RP2040 and RP2350) place in a particular kind of
 * memory. They are the ptl versions of the SDK's macros in pico/platform/sections.h.
 *
 * Every macro takes the owning class (or namespace or file) and the member's name, which are
 * joined into a section name such as ".time_critical.ptl_GpioIrqBase_handle_irq". Each
 * function or variable gets its own section, so --gc-sections can still drop it if unused.
 *
 * Put the macro before the declaration:
 *
 * @code
 * PTL_TIME_CRITICAL_SECTION(GpioIrqBase, handle_irq)
 * auto detail::GpioIrqBase::handle_irq_() noexcept -> void { ... }
 *
 * PTL_UNINITIALIZED_SECTION(app, boot_count)
 * std::uint32_t boot_count;
 * @endcode
 *
 * A function in a RAM section only runs from RAM if it is called: if the compiler inlines it
 * into a caller in flash, the inlined copy runs from flash. Add [[gnu::noinline]] where that
 * matters.
 */

/// @cond
#define PTL_SECTION_NAME_(section, cls, name) section ".ptl_" #cls "_" #name
/// @endcond

/**
 * @brief Places a function or variable in RAM instead of flash (SDK: __time_critical_func and
 * __not_in_flash).
 *
 * The startup code copies the section from flash to the main SRAM before main(). Use it for
 * code that must not stall on a flash (XIP) cache miss, such as interrupt handlers, or that
 * must keep running while flash is busy being erased or programmed.
 */
#define PTL_TIME_CRITICAL_SECTION(cls, name)                                                       \
   [[gnu::section(PTL_SECTION_NAME_(".time_critical", cls, name))]]

/**
 * @brief Places a function or variable in the "scratch X" SRAM bank (SDK: __scratch_x).
 *
 * A separate 4 KB bank (SRAM4 on RP2040, SRAM8 on RP2350), copied from flash at startup like
 * the main RAM sections. Code and data used by only one core can run here without competing
 * with the other core for the main SRAM. By default, core 1's stack takes the top 2 KB of this
 * bank.
 */
#define PTL_SCRATCH_X_SECTION(cls, name)                                                           \
   [[gnu::section(PTL_SECTION_NAME_(".scratch_x", cls, name))]]

/**
 * @brief Places a function or variable in the "scratch Y" SRAM bank (SDK: __scratch_y).
 *
 * Like scratch X, a separate 4 KB bank (SRAM5 on RP2040, SRAM9 on RP2350). By default, core
 * 0's stack takes the top 2 KB of this bank.
 */
#define PTL_SCRATCH_Y_SECTION(cls, name)                                                           \
   [[gnu::section(PTL_SECTION_NAME_(".scratch_y", cls, name))]]

/**
 * @brief Places an initialized variable at the end of .data (SDK: __after_data).
 *
 * The section is part of .data, so it is copied from flash at startup, but it comes after all
 * the ordinary .data. Mostly useful for large initialized buffers, to keep them after the rest
 * of .data.
 */
#define PTL_AFTER_DATA_SECTION(cls, name)                                                          \
   [[gnu::section(PTL_SECTION_NAME_(".after_data", cls, name))]]

/**
 * @brief Places a variable in RAM that the startup code leaves alone (SDK: __uninitialized_ram).
 *
 * The section is NOLOAD: the startup code neither copies nor zeroes it, so the variable keeps
 * its value across a reset that does not remove power, such as a watchdog reboot. Its value
 * after power-up is undefined. The variable must not have an initializer.
 */
#define PTL_UNINITIALIZED_SECTION(cls, name)                                                       \
   [[gnu::section(PTL_SECTION_NAME_(".uninitialized_data", cls, name))]]

/**
 * @brief Keeps a constant in flash, even in a copy-to-RAM build (SDK: __in_flash).
 *
 * In a PICO_COPY_TO_RAM build, everything is copied to RAM at startup, except this section.
 * Use it for large constant tables that do not need RAM speed. Writing to it faults.
 */
#define PTL_FLASH_SECTION(cls, name) [[gnu::section(PTL_SECTION_NAME_(".flashdata", cls, name))]]
