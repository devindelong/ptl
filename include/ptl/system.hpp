/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include "hardware/platform_defs.h"

#include <hardware/structs/sio.h>

#include <cstdint>

#if defined(__ARM_FEATURE_COPROC)
#   if (__ARM_FEATURE_COPROC & 0x1) && (__ARM_FEATURE_COPROC & 0x4)
#      define PTL_HAVE_GPIO_COPROCESSOR 1
#   else
#      define PTL_HAVE_GPIO_COPROCESSOR 0
#   endif
#endif // __ARM_FEATURE_COPROC

namespace ptl::system
{

#ifdef NUM_CORES
inline constexpr auto num_cores = std::size_t{NUM_CORES};
#endif

#ifdef NUM_DMA_CHANNELS
inline constexpr auto num_dma_channels = std::size_t{NUM_DMA_CHANNELS};
#endif

#ifdef NUM_DMA_TIMERS
inline constexpr auto num_dma_timers = std::size_t{NUM_DMA_TIMERS};
#endif

#ifdef NUM_DMA_IRQS
inline constexpr auto num_dma_irqs = std::size_t{NUM_DMA_IRQS};
#endif

#ifdef NUM_IRQS
inline constexpr auto num_irqs = std::size_t{NUM_IRQS};
#endif

#ifdef NUM_USER_IRQS
inline constexpr auto num_user_irqs = std::size_t{NUM_USER_IRQS};
#endif

#ifdef NUM_PIOS
inline constexpr auto num_pios = std::size_t{NUM_PIOS};
#endif

#ifdef NUM_PIO_STATE_MACHINES
inline constexpr auto num_pio_state_machines = std::size_t{NUM_PIO_STATE_MACHINES};
#endif

#ifdef NUM_PIO_IRQS
inline constexpr auto num_pio_irqs = std::size_t{NUM_PIO_IRQS};
#endif

#ifdef NUM_PWM_SLICES
inline constexpr auto num_pwm_slices = std::size_t{NUM_PWM_SLICES};
#endif

#ifdef NUM_PWM_IRQS
inline constexpr auto num_pwm_irqs = std::size_t{NUM_PWM_IRQS};
#endif

#ifdef NUM_SPIN_LOCKS
inline constexpr auto num_spin_locks = std::size_t{NUM_SPIN_LOCKS};
#endif

#ifdef NUM_UARTS
inline constexpr auto num_uarts = std::size_t{NUM_UARTS};
#endif

#ifdef NUM_I2CS
inline constexpr auto num_i2cs = std::size_t{NUM_I2CS};
#endif

#ifdef NUM_SPIS
inline constexpr auto num_spis = std::size_t{NUM_SPIS};
#endif

#ifdef NUM_GENERIC_TIMERS
inline constexpr auto num_generic_timers = std::size_t{NUM_GENERIC_TIMERS};
#endif

#ifdef NUM_ALARMS
inline constexpr auto num_alarms = std::size_t{NUM_ALARMS};
#endif

#ifdef ADC_BASE_PIN
inline constexpr auto adc_base_pin = ADC_BASE_PIN;
#endif

#ifdef NUM_ADC_CHANNELS
inline constexpr auto num_adc_channels = std::size_t{NUM_ADC_CHANNELS};
#endif

#ifdef NUM_RESETS
// NUM_RESETS is the highest reset block number, not the number of blocks.
inline constexpr auto num_resets = std::size_t{NUM_RESETS} + 1;
#endif

#ifdef NUM_BANK0_GPIOS
inline constexpr auto num_bank0_gpios = std::size_t{NUM_BANK0_GPIOS};
#endif

#ifdef NUM_QSPI_GPIOS
inline constexpr auto num_qspi_gpios = std::size_t{NUM_QSPI_GPIOS};
#endif

#ifdef PIO_INSTRUCTION_COUNT
inline constexpr auto pio_instruction_count = std::size_t{PIO_INSTRUCTION_COUNT};
#endif

#ifdef USBCTRL_DPRAM_SIZE
inline constexpr auto usbctrl_dpram_size = std::size_t{USBCTRL_DPRAM_SIZE};
#endif

#ifdef HAS_SIO_DIVIDER
inline constexpr auto has_sio_divider = HAS_SIO_DIVIDER;
#endif

#ifdef HAS_RP2040_RTC
inline constexpr auto has_rp2040_rtc = HAS_RP2040_RTC;
#endif

//
// clocks
//

#ifdef XOSC_HZ
inline constexpr auto xosc_hz = XOSC_HZ;
#endif

#ifdef SYS_CLK_HZ
inline constexpr auto sys_clk_hz = SYS_CLK_HZ;
#endif

#ifdef USB_CLK_HZ
inline constexpr auto usb_clk_hz = USB_CLK_HZ;
#endif

#ifdef XOSC_KHZ
inline constexpr auto xosc_khz = XOSC_KHZ;
#endif

/**
 * @brief Gets the number of the core running the caller.
 *
 * Reads SIO's CPUID register, which reads differently on each core. Does the same as the SDK's
 * get_core_num().
 *
 * @return 0 on core 0, 1 on core 1.
 */
[[nodiscard]] inline auto current_core() noexcept -> std::uint32_t
{
   return sio_hw->cpuid;
}

} // namespace ptl::system
