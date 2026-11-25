/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <cstdint>

namespace ptl
{

/**
 * @brief Why an ADC sample is not valid.
 */
enum class AdcError : std::uint8_t
{
   conversion, ///< The ADC reported an error during the conversion; the result is not valid
   fifo_empty, ///< The FIFO had no sample to read; try again later
};

/**
 * @brief Settings for the ADC's sample FIFO.
 */
struct AdcFifoConfig
{
   /// Raise the FIFO interrupt and DMA request once the FIFO holds at least this many samples.
   /// In the range [1, BasicAdc::fifo_depth]: [1, 4] on RP2040, [1, 8] on RP2350.
   std::uint8_t threshold{1};

   /// Raise a DMA request (DREQ_ADC) while the FIFO is at or above the threshold.
   bool dma{false};

   /// Shift each sample right by 4 bits so it fits in a byte, for 8-bit DMA transfers.
   bool shift_to_byte{false};
};

} // namespace ptl
