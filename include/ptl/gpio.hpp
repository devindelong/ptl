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

#include "ptl/gpio/constants.hpp"
#include "ptl/gpio/gpio.hpp"
#include "ptl/gpio/gpio_enums.hpp"
#include "ptl/gpio/gpio_group.hpp"
#include "ptl/gpio/gpio_irq.hpp"
#include "ptl/gpio/gpio_pad.hpp"
#include "ptl/gpio/gpio_pad_group.hpp"
#include "ptl/gpio/gpio_traits.hpp"
#include "ptl/gpio/scoped_gpio.hpp"

// The GPIO coprocessor is only on RP2350's Cortex-M33 cores, not RP2040 or RP2350's RISC-V cores.
#if PTL_HAVE_GPIO_COPROCESSOR
#   include "ptl/gpio/gpio_coprocessor.hpp"
#endif
