/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/platform_defs.h>
#include <hardware/structs/clocks.h>
#include <hardware/structs/pll.h>
#include <hardware/structs/xosc.h>

#include <cstdint>
#include <optional>

namespace ptl
{

/**
 * @brief The clock generators Clocks can report on.
 *
 * The values are the generators' indices in the CLOCKS block. The GPOUT clocks are not included.
 */
enum class ClockGenerator : std::uint8_t
{
   ref = clk_ref,   ///< Reference clock. Drives the tick generators (timers, watchdog)
   sys = clk_sys,   ///< System clock. Drives the processors, bus fabric and I2C
   peri = clk_peri, ///< Peripheral clock. Drives UART and SPI
   usb = clk_usb,   ///< USB reference clock. Must be 48 MHz for USB
   adc = clk_adc,   ///< ADC clock. Must be 48 MHz for the ADC
#if PICO_RP2040
   rtc = clk_rtc, ///< RTC clock (RP2040 only)
#else
   hstx = clk_hstx, ///< HSTX clock (RP2350 only)
#endif
};

/**
 * @brief Reads the frequencies of the clock generators from the CLOCKS, PLL and XOSC registers.
 *
 * All members are static. This only reads: the SDK's runtime still sets up the clocks at boot.
 * Each call follows the clock's source selection down to the crystal and applies the dividers,
 * so it reflects the hardware as it is now, not a value cached when the clock was configured.
 *
 * The crystal frequency is XOSC_HZ from the SDK's board header (12 MHz unless the board says
 * otherwise). The ring oscillators (ROSC, LPOSC) and the GPIN pins have no frequency recorded in
 * any register, so a clock running from one of them has no known frequency.
 *
 * @code
 * if (const auto hz = ptl::Clocks::frequency(ptl::ClockGenerator::sys))
 * {
 *    // use *hz
 * }
 * @endcode
 */
class Clocks
{
public:
   /**
    * @brief Gets the frequency of a clock generator's output.
    *
    * A fractional divider can give a fractional frequency, which is rounded down.
    *
    * @param clock The clock to read.
    * @return The frequency in Hz, 0 if the clock or its source is stopped, or empty if the clock
    * runs from a source whose frequency is unknown (ROSC, LPOSC or a GPIN pin).
    */
   [[nodiscard]] static auto frequency(ClockGenerator clock) noexcept
      -> std::optional<std::uint32_t>
   {
      // Generators without a glitchless mux can be stopped with their ENABLE bit. The ENABLE bit
      // is in the same place for all of them.
      if (
         clock != ClockGenerator::ref and clock != ClockGenerator::sys and
         not(ctrl_(clock) & CLOCKS_CLK_PERI_CTRL_ENABLE_BITS))
      {
         return 0;
      }

      return source_frequency_(source_(clock))
         .transform([clock](std::uint32_t hz) { return divide_(hz, clock); });
   }

private:
   // Where a clock generator takes its input from.
   enum class Source_ : std::uint8_t
   {
      unknown,   // ROSC, LPOSC, a GPIN pin, or the USB PLL's reference passthrough
      xosc,      // The crystal oscillator
      sys_pll,   // PLL_SYS
      usb_pll,   // PLL_USB
      ref_clock, // The output of clk_ref
      sys_clock, // The output of clk_sys
   };

   [[nodiscard]] static auto hw_(ClockGenerator clock) noexcept -> clock_hw_t&
   {
      return clocks_hw->clk[static_cast<std::uint8_t>(clock)];
   }

   [[nodiscard]] static auto ctrl_(ClockGenerator clock) noexcept -> std::uint32_t
   {
      return hw_(clock).ctrl;
   }

   // Decodes the clock's CTRL register into the source it runs from. The source numbering is
   // different for each generator, so each has its own decoder.
   [[nodiscard]] static auto source_(ClockGenerator clock) noexcept -> Source_
   {
      const auto ctrl = ctrl_(clock);

      switch (clock)
      {
      case ClockGenerator::ref:
         return decode_ref_(ctrl);
      case ClockGenerator::sys:
         return decode_sys_(ctrl);
      case ClockGenerator::peri:
         return decode_peri_(ctrl);
#if !PICO_RP2040
      case ClockGenerator::hstx:
         return decode_hstx_(ctrl);
#endif
      default:
         return decode_default_(ctrl);
      }
   }

   // The aux mux selection of every generator except clk_ref, which is at the same bits (7:5).
   [[nodiscard]] static constexpr auto aux_(std::uint32_t ctrl) noexcept -> std::uint32_t
   {
      return (ctrl & CLOCKS_CLK_SYS_CTRL_AUXSRC_BITS) >> CLOCKS_CLK_SYS_CTRL_AUXSRC_LSB;
   }

   // clk_ref: the glitchless mux picks ROSC, XOSC, LPOSC (RP2350) or the aux mux.
   [[nodiscard]] static constexpr auto decode_ref_(std::uint32_t ctrl) noexcept -> Source_
   {
      switch ((ctrl & CLOCKS_CLK_REF_CTRL_SRC_BITS) >> CLOCKS_CLK_REF_CTRL_SRC_LSB)
      {
      case CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC:
         return Source_::xosc;
      case CLOCKS_CLK_REF_CTRL_SRC_VALUE_CLKSRC_CLK_REF_AUX:
      {
         // clk_ref's aux mux is narrower than the others (6:5).
         const auto aux =
            (ctrl & CLOCKS_CLK_REF_CTRL_AUXSRC_BITS) >> CLOCKS_CLK_REF_CTRL_AUXSRC_LSB;
         return aux == CLOCKS_CLK_REF_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB ? Source_::usb_pll
                                                                       : Source_::unknown;
      }
      default: // ROSC, or LPOSC on RP2350
         return Source_::unknown;
      }
   }

   // clk_sys: the glitchless mux picks clk_ref or the aux mux.
   [[nodiscard]] static constexpr auto decode_sys_(std::uint32_t ctrl) noexcept -> Source_
   {
      if (
         ((ctrl & CLOCKS_CLK_SYS_CTRL_SRC_BITS) >> CLOCKS_CLK_SYS_CTRL_SRC_LSB) ==
         CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLK_REF)
      {
         return Source_::ref_clock;
      }

      switch (aux_(ctrl))
      {
      case CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS:
         return Source_::sys_pll;
      case CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB:
         return Source_::usb_pll;
      case CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_XOSC_CLKSRC:
         return Source_::xosc;
      default: // ROSC, GPIN0, GPIN1
         return Source_::unknown;
      }
   }

   // clk_peri: aux mux only.
   [[nodiscard]] static constexpr auto decode_peri_(std::uint32_t ctrl) noexcept -> Source_
   {
      switch (aux_(ctrl))
      {
      case CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS:
         return Source_::sys_clock;
      case CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS:
         return Source_::sys_pll;
      case CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB:
         return Source_::usb_pll;
      case CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_XOSC_CLKSRC:
         return Source_::xosc;
      default: // ROSC, GPIN0, GPIN1
         return Source_::unknown;
      }
   }

#if !PICO_RP2040
   // clk_hstx (RP2350): aux mux only.
   [[nodiscard]] static constexpr auto decode_hstx_(std::uint32_t ctrl) noexcept -> Source_
   {
      switch (aux_(ctrl))
      {
      case CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLK_SYS:
         return Source_::sys_clock;
      case CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS:
         return Source_::sys_pll;
      case CLOCKS_CLK_HSTX_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB:
         return Source_::usb_pll;
      default: // GPIN0, GPIN1
         return Source_::unknown;
      }
   }
#endif

   // clk_usb, clk_adc and clk_rtc (RP2040): aux mux only, and all three number their sources the
   // same way.
   [[nodiscard]] static constexpr auto decode_default_(std::uint32_t ctrl) noexcept -> Source_
   {
      switch (aux_(ctrl))
      {
      case CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB:
         return Source_::usb_pll;
      case CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS:
         return Source_::sys_pll;
      case CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_XOSC_CLKSRC:
         return Source_::xosc;
      default: // ROSC, GPIN0, GPIN1
         return Source_::unknown;
      }
   }

   [[nodiscard]] static auto source_frequency_(Source_ source) noexcept
      -> std::optional<std::uint32_t>
   {
      switch (source)
      {
      case Source_::xosc:
         return xosc_frequency_();
      case Source_::sys_pll:
         return pll_frequency_(*pll_sys_hw);
      case Source_::usb_pll:
         return pll_frequency_(*pll_usb_hw);
      case Source_::ref_clock:
         return frequency(ClockGenerator::ref);
      case Source_::sys_clock:
         return frequency(ClockGenerator::sys);
      case Source_::unknown:
         break;
      }
      return std::nullopt;
   }

   // The crystal frequency once XOSC is running and stable, otherwise 0.
   [[nodiscard]] static auto xosc_frequency_() noexcept -> std::uint32_t
   {
      return (xosc_hw->status & XOSC_STATUS_STABLE_BITS) ? std::uint32_t{XOSC_HZ} : 0;
   }

   // FOUTPOSTDIV = (FREF / REFDIV) * FBDIV / (POSTDIV1 * POSTDIV2), with FREF the crystal.
   [[nodiscard]] static auto pll_frequency_(const pll_hw_t& pll) noexcept -> std::uint32_t
   {
      constexpr auto power_down_bits =
         PLL_PWR_PD_BITS | PLL_PWR_VCOPD_BITS | PLL_PWR_POSTDIVPD_BITS;
      if (pll.pwr & power_down_bits)
      {
         return 0;
      }

      const auto ref = xosc_frequency_();
      if (pll.cs & PLL_CS_BYPASS_BITS)
      {
         return ref;
      }

      const auto refdiv = (pll.cs & PLL_CS_REFDIV_BITS) >> PLL_CS_REFDIV_LSB;
      const auto fbdiv = (pll.fbdiv_int & PLL_FBDIV_INT_BITS) >> PLL_FBDIV_INT_LSB;
      const auto postdiv1 = (pll.prim & PLL_PRIM_POSTDIV1_BITS) >> PLL_PRIM_POSTDIV1_LSB;
      const auto postdiv2 = (pll.prim & PLL_PRIM_POSTDIV2_BITS) >> PLL_PRIM_POSTDIV2_LSB;

      // The hardware does not allow 0 for any of these, so a 0 means the PLL is not set up.
      const auto divisor = refdiv * postdiv1 * postdiv2;
      if (divisor == 0)
      {
         return 0;
      }
      return static_cast<std::uint32_t>(std::uint64_t{ref} * fbdiv / divisor);
   }

   // The integer and fractional fields of a generator's DIV register. The fraction, if any, is
   // the bits below the integer, so the register reads as a fixed-point number with int_lsb
   // fractional bits.
   struct DivFields_
   {
      std::uint32_t int_bits;
      std::uint32_t int_lsb;
      std::uint32_t frac_bits;
   };

   [[nodiscard]] static constexpr auto div_fields_(ClockGenerator clock) noexcept -> DivFields_
   {
      switch (clock)
      {
      case ClockGenerator::ref:
         return {CLOCKS_CLK_REF_DIV_INT_BITS, CLOCKS_CLK_REF_DIV_INT_LSB, 0};
      case ClockGenerator::sys:
         return {
            CLOCKS_CLK_SYS_DIV_INT_BITS, CLOCKS_CLK_SYS_DIV_INT_LSB, CLOCKS_CLK_SYS_DIV_FRAC_BITS};
      case ClockGenerator::peri:
#if PICO_RP2040
         return {0, 0, 0}; // No divider on RP2040.
#else
         return {CLOCKS_CLK_PERI_DIV_INT_BITS, CLOCKS_CLK_PERI_DIV_INT_LSB, 0};
#endif
      case ClockGenerator::usb:
         return {CLOCKS_CLK_USB_DIV_INT_BITS, CLOCKS_CLK_USB_DIV_INT_LSB, 0};
      case ClockGenerator::adc:
         return {CLOCKS_CLK_ADC_DIV_INT_BITS, CLOCKS_CLK_ADC_DIV_INT_LSB, 0};
#if PICO_RP2040
      case ClockGenerator::rtc:
         return {
            CLOCKS_CLK_RTC_DIV_INT_BITS, CLOCKS_CLK_RTC_DIV_INT_LSB, CLOCKS_CLK_RTC_DIV_FRAC_BITS};
#else
      case ClockGenerator::hstx:
         return {CLOCKS_CLK_HSTX_DIV_INT_BITS, CLOCKS_CLK_HSTX_DIV_INT_LSB, 0};
#endif
      }
      return {0, 0, 0};
   }

   // Applies the clock generator's divider to its input frequency.
   [[nodiscard]] static auto divide_(std::uint32_t hz, ClockGenerator clock) noexcept
      -> std::uint32_t
   {
      const auto [int_bits, int_lsb, frac_bits] = div_fields_(clock);
      if (int_bits == 0)
      {
         return hz;
      }

      const auto div = static_cast<std::uint32_t>(hw_(clock).div);
      auto integer = std::uint64_t{(div & int_bits) >> int_lsb};
      if (integer == 0)
      {
#if PICO_RP2040
         // RP2040 datasheet: 0 divides by 2^16.
         integer = std::uint64_t{1} << 16;
#else
         // RP2350 datasheet: 0 divides by the field's maximum plus one.
         integer = std::uint64_t{int_bits >> int_lsb} + 1;
#endif
      }

      // hz / (integer + frac / 2^int_lsb), worked in fixed point.
      const auto divisor = (integer << int_lsb) | (div & frac_bits);
      return static_cast<std::uint32_t>((std::uint64_t{hz} << int_lsb) / divisor);
   }
};

} // namespace ptl
