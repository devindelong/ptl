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

namespace ptl::devices::spi
{

enum class Rfm95Register : std::uint8_t
{
   FIFO = 0x00,                 ///< FIFO data port; does not auto-increment.
   OP_MODE = 0x01,              ///< Long range mode, band selection, operating mode.
   FRF_MSB = 0x06,              ///< Carrier frequency, bits 23:16.
   FRF_MID = 0x07,              ///< Carrier frequency, bits 15:8.
   FRF_LSB = 0x08,              ///< Carrier frequency, bits 7:0; writing here latches it.
   PA_CONFIG = 0x09,            ///< PA select, max power, output power.
   PA_RAMP = 0x0A,              ///< PA ramp time; left at the 40 us default.
   OCP = 0x0B,                  ///< Over-current protection enable and trim.
   LNA = 0x0C,                  ///< LNA gain and the high frequency boost bits.
   FIFO_ADDR_PTR = 0x0D,        ///< Read/write pointer into the 256 byte FIFO.
   FIFO_TX_BASE_ADDR = 0x0E,    ///< Where a transmit payload starts in the FIFO.
   FIFO_RX_BASE_ADDR = 0x0F,    ///< Where a received payload starts in the FIFO.
   FIFO_RX_CURRENT_ADDR = 0x10, ///< Start of the packet just received (read only).
   IRQ_FLAGS_MASK = 0x11,       ///< A set bit suppresses the matching interrupt.
   IRQ_FLAGS = 0x12,            ///< Interrupt flags; write a one to clear.
   RX_NB_BYTES = 0x13,          ///< Payload length of the last packet (read only).
   MODEM_STAT = 0x18,           ///< Live modem status and the last header's rate (read only).
   PKT_SNR_VALUE = 0x19,        ///< Signed SNR of the last packet, 0.25 dB steps (read only).
   PKT_RSSI_VALUE = 0x1A,       ///< RSSI of the last packet, needs the band offset (read only).
   RSSI_VALUE = 0x1B,           ///< Current wideband RSSI (read only).
   MODEM_CONFIG_1 = 0x1D,       ///< Bandwidth, coding rate, implicit header bit.
   MODEM_CONFIG_2 = 0x1E,       ///< Spreading factor, CRC enable, symbol timeout bits 9:8.
   SYMB_TIMEOUT_LSB = 0x1F,     ///< Symbol timeout, bits 7:0.
   PREAMBLE_MSB = 0x20,         ///< Preamble length in symbols, bits 15:8.
   PREAMBLE_LSB = 0x21,         ///< Preamble length in symbols, bits 7:0.
   PAYLOAD_LENGTH = 0x22,       ///< Transmit length, or the fixed length in implicit mode.
   MAX_PAYLOAD_LENGTH = 0x23,   ///< Receive length ceiling; oversized packets are dropped.
   MODEM_CONFIG_3 = 0x26,       ///< Low data rate optimisation and automatic gain control.
   DETECT_OPTIMIZE = 0x31,      ///< Detection optimisation, differs for SF6.
   INVERT_IQ = 0x33,            ///< I/Q inversion; downlink convention in LoRaWAN.
   DETECTION_THRESHOLD = 0x37,  ///< Detection threshold, differs for SF6.
   SYNC_WORD = 0x39,            ///< Network sync word; 0x12 private, 0x34 LoRaWAN.
   DIO_MAPPING_1 = 0x40,        ///< Function mapping for DIO0 through DIO3.
   DIO_MAPPING_2 = 0x41,        ///< Function mapping for DIO4 and DIO5.
   VERSION = 0x42,              ///< Silicon revision; 0x12 on every SX1276 seen so far.
   PA_DAC = 0x4D,               ///< Enables the +20 dBm PA_BOOST mode.
};

/// @brief Operating modes, written to the low three bits of `op_mode`.
/// @details Default is STANDBY
enum class Rfm95Mode : std::uint8_t
{
   SLEEP = 0b000,        ///< Lowest power; the only mode where LoRa/FSK can be switched.
   STANDBY = 0b001,      ///< Oscillator and baseband running, radio idle.
   FREQUENCY_TX = 0b010, ///< Synthesiser tuned to the transmit frequency.
   TRANSMIT = 0b011,     ///< Sends the FIFO contents, then falls back to standby.
   FREQUENCY_RX = 0b100, ///< Synthesiser tuned to the receive frequency.
   RECEIVE = 0b101,      ///< Continuous receive; stays until told otherwise.
   // LoRa specific modes.
   RECEIVE_ONCE = 0b110,            ///< Single receive; gives up after the symbol timeout.
   DETECT_CHANNEL_ACTIVITY = 0b111, ///< Listens for a preamble, then returns to standby.
};

/// @brief Bit positions shared by `irq_flags` and `irq_flags_mask`.
enum class Rfm95IrqFlags : std::uint8_t
{
   NONE = 0x00,                ///< No bits set; the identity for the bitwise operators.
   CAD_DETECTED = 0x01,        ///< Channel activity detection found a preamble.
   FHSS_CHANGE_CHANNEL = 0x02, ///< Frequency hopping wants the next channel.
   CAD_DONE = 0x04,            ///< Channel activity detection finished.
   TRANSMIT_DONE = 0x08,       ///< The payload has left the antenna.
   VALID_HEADER = 0x10,        ///< A header passed its CRC; a payload is arriving.
   PAYLOAD_CRC_ERROR = 0x20,   ///< The payload CRC failed; discard the packet.
   RECEIVE_DONE = 0x40,        ///< A packet is sitting in the FIFO.
   RECEIVE_TIMEOUT = 0x80,     ///< Single receive expired without a preamble.
   ALL = 0xFF,                 ///< Every bit; handy for a blanket clear.
};

/// @brief What DIO0 signals, written to the top two bits of `dio_mapping_1`.
///
/// DIO0 is the only line the driver maps; it is what the Adafruit breakout
/// brings out as `G0`.
enum class Rfm95Dio0 : std::uint8_t
{
   receive_done = 0b00,  ///< Asserts on `receive_done`; the reset default.
   transmit_done = 0b01, ///< Asserts on `transmit_done`.
   cad_done = 0b10,      ///< Asserts on `cad_done`.
};

// ---------------------------------------------------------------------------
// modem parameters
// ---------------------------------------------------------------------------

/// @brief Signal bandwidth, written to the top nibble of `modem_config_1`.
///
/// Wider is faster but less sensitive, roughly 3 dB per doubling. Anything
/// below 62.5 kHz relies on a temperature compensated crystal, which the
/// module does not have.
enum class Rfm95Bandwidth : std::uint8_t
{
   BW_7K8 = 0,   ///< 7.8 kHz.
   BW_10K4 = 1,  ///< 10.4 kHz.
   BW_15K6 = 2,  ///< 15.6 kHz.
   BW_20K8 = 3,  ///< 20.8 kHz.
   BW_31K25 = 4, ///< 31.25 kHz.
   BW_41K7 = 5,  ///< 41.7 kHz.
   BW_62K5 = 6,  ///< 62.5 kHz.
   BW_125K = 7,  ///< 125 kHz; the usual starting point and the driver default.
   BW_250K = 8,  ///< 250 kHz.
   BW_500K = 9,  ///< 500 kHz; needs the errata 2.1 workaround, not yet implemented.
};

/// @brief Chips per symbol, written to the top nibble of `modem_config_2`.
///
/// Each step up doubles the time on air and buys roughly 2.5 dB of link budget.
enum class Rfm95SpreadingFactor : std::uint8_t
{
   SF_6 = 6,   ///< Fastest; implicit header only, and needs its own detection settings.
   SF_7 = 7,   ///< The driver default.
   SF_8 = 8,   ///< About twice the air time of SF7.
   SF_9 = 9,   ///< A common compromise for a few hundred byte payloads.
   SF_10 = 10, ///< Past here a 255 byte payload takes seconds to send.
   SF_11 = 11, ///< Symbol time passes 16 ms at 125 kHz; low data rate optimisation kicks in.
   SF_12 = 12, ///< Longest range, slowest, and the heaviest duty cycle cost.
};

/// @brief Forward error correction ratio, written to bits 3:1 of `modem_config_1`.
enum class Rfm95CodingRate : std::uint8_t
{
   CR_4_5 = 1, ///< Least overhead; the driver default.
   CR_4_6 = 2, ///< One extra parity bit per four; detects two errors.
   CR_4_7 = 3, ///< Corrects a single bit error per code word.
   CR_4_8 = 4, ///< Most robust, and about 60% more time on air than 4/5.
};

/// @brief Everything the driver needs to bring the modem up.
///
/// Both ends of a link must agree on frequency, bandwidth, spreading factor,
/// coding rate, sync word and CRC setting, or they will not hear each other.
struct Rfm95Config
{
   /// Carrier in Hz; 902-928 in the US, 863-870 in the EU.
   std::uint32_t frequency_hz{915'000'000};
   /// 2 to 20 dBm on PA_BOOST; above 17 enables the PA_DAC boost.
   std::int8_t tx_power_dbm{17};
   /// Signal bandwidth.
   Rfm95Bandwidth bandwidth{Rfm95Bandwidth::BW_125K};
   /// Chips per symbol.
   Rfm95SpreadingFactor spreading_factor{Rfm95SpreadingFactor::SF_7};
   /// Forward error correction.
   Rfm95CodingRate coding_rate{Rfm95CodingRate::CR_4_5};
   /// Preamble length; 6 or more, and both ends must match.
   std::uint16_t preamble_symbols{8};
   /// 0x12 for private networks, 0x34 for LoRaWAN.
   std::uint8_t sync_word{0x12};
   /// Append and check a payload CRC.
   bool crc_enabled{true};
   /// Omit the header; forced on for SF6.
   bool implicit_header{false};
   /// Payload length agreed in advance, implicit header only.
   std::uint8_t fixed_payload_length{0};
   /// Let the part manage LNA gain.
   bool agc_auto{true};
};

/// @brief Link quality of a received packet.
struct Rfm95PacketInfo
{
   /// Payload bytes written to the destination.
   std::size_t length{};
   /// Received signal strength, already band corrected.
   std::int16_t rssi_dbm{};
   /// Signal to noise ratio in quarter dB steps; may be negative.
   std::int16_t snr_quarter_db{};

   /// @brief SNR rounded toward zero, in whole dB.
   /// @return The signal to noise ratio in dB.
   [[nodiscard]] constexpr std::int16_t snr_db() const noexcept
   {
      return static_cast<std::int16_t>(snr_quarter_db / 4);
   }
};

} // namespace ptl::devices::spi
