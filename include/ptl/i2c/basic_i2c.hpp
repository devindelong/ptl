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
#include "ptl/i2c/i2c_error.hpp"
#include "ptl/i2c/i2c_timing.hpp"
#include "ptl/register/atomic.hpp"

#include <hardware/structs/i2c.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <pico/platform/common.h>

namespace ptl
{

enum class I2cBegin : bool
{
   start,
   restart
};

enum class I2cEnd : bool
{
   stop,
   hold
};

/**
 * @brief Register-level interface to an I2C (DW_apb_i2c) block.
 *
 * All members are static. This holds the pieces shared by controller and target modes; it does no
 * transfers itself. RP2040 and RP2350 use the same I2C block.
 *
 * @tparam Address The base address of the I2C register block.
 */
template <std::uintptr_t Address>
class BasicI2c
{
   struct DataCommandArgs
   {
      std::uint8_t data;
      bool restart{false};
      bool stop{false};
      bool is_read{false};
   };

public:
   /// Depth of each of the TX and RX FIFOs.
   static constexpr auto hardware_buffer_capacity = std::size_t{16};

   /**
    * @brief Checks if a 7-bit I2C address is reserved by the I2C specification.
    *
    * Addresses 0x00 to 0x07 and 0x78 to 0x7F are reserved for general call, CBUS, HS-mode, 10-bit
    * addressing and future use.
    *
    * @param address The 7-bit address.
    * @return True if reserved.
    */
   [[nodiscard]] static constexpr auto is_reserved_address(std::uint8_t address) noexcept -> bool
   {
      // I2C spec reserves 0b000'0xxx and 0b111'1xxx; everything between is usable.
      static constexpr std::uint8_t first_usable_addr = 0b000'1000; // 0x08
      static constexpr std::uint8_t last_usable_addr = 0b111'0111;  // 0x77

      return address < first_usable_addr || address > last_usable_addr;
   }

   [[nodiscard]] static constexpr auto is_valid_address(std::uint8_t address) noexcept -> bool
   {
      static constexpr auto MAX_I2C_ADDRESS = std::uint8_t{127};
      return (address <= MAX_I2C_ADDRESS && !is_reserved_address(address));
   }

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The I2C register struct.
    */
   [[nodiscard]] static auto hw() noexcept -> i2c_hw_t&
   {
      return *reinterpret_cast<i2c_hw_t*>(Address);
   }

   [[nodiscard]] static consteval auto hardware_address() noexcept -> std::uint32_t
   {
      return Address;
   }

   // ------------------------------------------------------------------------------------
   // Read/Write data only
   // ------------------------------------------------------------------------------------

   // Unchecked write to data buffer.
   static auto write_raw(std::byte data) noexcept -> void
   {
      hw().data_cmd = std::to_integer<std::uint32_t>(data);
   }

   // Unchecked read of data buffer.
   [[nodiscard]] static auto read_raw() noexcept -> std::byte
   {
      return static_cast<std::byte>(hw().data_cmd & I2C_IC_DATA_CMD_DAT_BITS);
   }

   [[nodiscard]] static auto try_write(std::byte data) noexcept -> bool
   {
      if (transmit_buffer_full())
      {
         return false;
      }

      write_raw(data);
      return true;
   }

   // out param version
   static auto try_read(std::byte& out) noexcept -> bool
   {
      if (receive_buffer_empty())
      {
         return false;
      }

      out = read_raw();
      return true;
   }

   // optional version
   [[nodiscard]] static auto try_read() noexcept -> std::optional<std::byte>
   {
      if (receive_buffer_empty())
      {
         return {};
      }

      return read_raw();
   }

   // ------------------------------------------------------------------------------------
   // Write full data command (start, stop, R/W, data)
   // ------------------------------------------------------------------------------------

   static auto write_command(DataCommandArgs command) noexcept -> void
   {
      hw().data_cmd = build_data_command_(command);
   }

   [[nodiscard]] static auto try_write_command(DataCommandArgs command) noexcept -> bool
   {
      if (transmit_buffer_full())
      {
         return false;
      }

      write_command(command);
      return true;
   }

   // ------------------------------------------------------------------------------------
   // Enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the I2C block.
    */
   static auto enable() noexcept -> void
   {
      atomic_register_set(hw().enable, I2C_IC_ENABLE_ENABLE_BITS);
   }

   /**
    * @brief Requests that the I2C block be disabled.
    *
    * The block does not disable immediately. Poll is_enabled() until it returns false before
    * changing registers that require the block to be disabled.
    */
   static auto disable() noexcept -> void
   {
      atomic_register_clear(hw().enable, I2C_IC_ENABLE_ENABLE_BITS);
   }

   /**
    * @brief Checks whether the I2C block is enabled.
    * @return True until a disable request has taken effect.
    */
   [[nodiscard]] static auto is_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().enable_status & I2C_IC_ENABLE_STATUS_IC_EN_BITS);
   }

   /**
    * @brief Asks the controller to abort the current transfer.
    *
    * The controller flushes the TX FIFO, sends STOP and raises TX_ABRT with ABRT_USER_ABRT once
    * the abort is complete. Only valid in controller mode while enabled.
    */
   static auto abort() noexcept -> void
   {
      atomic_register_set(hw().enable, I2C_IC_ENABLE_ABORT_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Baud rate
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the SCL frequency as close as possible to the requested rate.
    *
    * The cycles the hardware adds to each SCL period are allowed for, so the actual rate differs
    * from the requested one only by rounding to a whole number of clock cycles.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param baudrate The requested rate in Hz, up to I2cMode::fast_plus.
    * @param clock_hz The frequency of the clock that drives the I2C block, in Hz.
    * @return The actual baud rate, or I2cErrorCode::invalid_baudrate if the rate cannot be
    * produced from that clock.
    */
   static auto set_baudrate(std::uint32_t baudrate, std::uint32_t clock_hz) noexcept
      -> I2cExpected<std::uint32_t>
   {
      if (baudrate == 0 or baudrate > i2c_timing::fast_plus.baudrate)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }

      // Every time below is a count of cycles of the clock that drives the I2C block.

      // Cycles in one SCL period: clock_hz / baudrate, rounded to the nearest cycle by adding
      // half the divisor first. At 150 MHz and 400 kHz this is 375.
      const auto period = (clock_hz + baudrate / 2) / baudrate;

      // Turn the period into register values, allowing for the cycles the hardware adds; see
      // i2c_timing::scl_counts. For 375 cycles that is 224 low, 129 high and a spike filter of 14.
      const auto counts = i2c_timing::scl_counts(period);
      if (not counts)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }
      const auto [low, high, spike_filter] = *counts;

      // SDA must keep its value after SCL starts to fall, until SCL has finished falling. The
      // specification allows a fall to take 300 ns, or 120 ns on a fast-mode-plus bus, so SDA is
      // held for that long.
      const auto hold_time = (baudrate < i2c_timing::fast_plus.baudrate)
                                ? i2c_timing::fast.max_fall_time
                                : i2c_timing::fast_plus.max_fall_time;
      const auto hold = i2c_timing::cycles_for(clock_hz, hold_time);

      // The hold has to end before SCL rises again, or the rate is too fast for this clock.
      if (hold > low - i2c_timing::sda_hold_margin)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }

      // The fast-mode speed setting is used for every rate, so the fast-mode (FS) count registers
      // are the ones in use, including for standard mode and fast-mode plus.
      hw().fs_scl_hcnt = high;
      hw().fs_scl_lcnt = low;
      hw().fs_spklen = spike_filter;

      // Replace only the transmit hold field; the register also holds the receive hold.
      hw().sda_hold = (hw().sda_hold & ~I2C_IC_SDA_HOLD_IC_SDA_TX_HOLD_BITS) |
                      (hold << I2C_IC_SDA_HOLD_IC_SDA_TX_HOLD_LSB);

      return i2c_timing::actual_baudrate(clock_hz, low, high, spike_filter);
   }

   /**
    * @brief Gets the SCL frequency the hardware produces, not counting bus rise and fall times.
    * @param clock_hz The frequency of the clock that drives the I2C block, in Hz.
    * @return The baud rate in Hz.
    */
   [[nodiscard]] static auto baudrate(std::uint32_t clock_hz) noexcept -> std::uint32_t
   {
      return i2c_timing::actual_baudrate(
         clock_hz, hw().fs_scl_lcnt, hw().fs_scl_hcnt, hw().fs_spklen);
   }

   // ------------------------------------------------------------------------------------
   // Target address
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the address the controller talks to.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param address The 7-bit target address.
    */
   static auto set_target(std::uint8_t address) noexcept -> void { hw().tar = address; }

   /**
    * @brief Gets the address the controller talks to.
    * @return The 7-bit target address.
    */
   [[nodiscard]] static auto target() noexcept -> std::uint8_t
   {
      return static_cast<std::uint8_t>(hw().tar & I2C_IC_TAR_IC_TAR_BITS);
   }

   // ------------------------------------------------------------------------------------
   // FIFOs
   // ------------------------------------------------------------------------------------

   [[nodiscard]] static auto transmit_buffer_size() noexcept -> std::size_t { return hw().txflr; }

   [[nodiscard]] static auto receive_buffer_size() noexcept -> std::size_t { return hw().rxflr; }

   /**
    * @brief Gets available space in the TX FIFO buffer.
    */
   [[nodiscard]] static auto transmit_buffer_available() noexcept -> std::size_t
   {
      return hardware_buffer_capacity - transmit_buffer_size();
   }

   /**
    * @brief Gets the number of elements in the RX FIFO buffer.
    */
   [[nodiscard]] static auto receive_buffer_available() noexcept -> std::size_t
   {
      return hardware_buffer_capacity - receive_buffer_size();
   }

   /**
    * @brief Checks whether the TX FIFO is full.
    */
   [[nodiscard]] static auto transmit_buffer_full() noexcept -> bool
   {
      return not static_cast<bool>(hw().status & I2C_IC_STATUS_TFNF_BITS);
   }

   /**
    * @brief Checks whether the TX FIFO is empty.
    */
   [[nodiscard]] static auto transmit_buffer_empty() noexcept -> bool
   {
      return static_cast<bool>(hw().status & I2C_IC_STATUS_TFE_BITS);
   }

   /**
    * @brief Checks whether the RX FIFO is empty.
    */
   [[nodiscard]] static auto receive_buffer_empty() noexcept -> bool
   {
      return not static_cast<bool>(hw().status & I2C_IC_STATUS_RFNE_BITS);
   }

   /**
    * @brief Checks whether the RX FIFO is full.
    */
   [[nodiscard]] static auto receive_buffer_full() noexcept -> bool
   {
      return static_cast<bool>(hw().status & I2C_IC_STATUS_RFF_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Interrupt status
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets the raw interrupt status, before masking.
    * @return The IC_RAW_INTR_STAT register.
    */
   [[nodiscard]] static auto raw_interrupts() noexcept -> std::uint32_t
   {
      return hw().raw_intr_stat;
   }

   /**
    * @brief Gets the reason for the last transfer abort.
    *
    * The value is only valid while TX_ABRT is raised and is cleared by clear_abort().
    *
    * @return The IC_TX_ABRT_SOURCE register.
    */
   [[nodiscard]] static auto abort_source() noexcept -> std::uint32_t
   {
      return hw().tx_abrt_source;
   }

   /**
    * @brief Clears TX_ABRT and the abort source, and releases the TX FIFO after an abort.
    */
   static auto clear_abort() noexcept -> void { read_to_clear_(hw().clr_tx_abrt); }

   /**
    * @brief Clears STOP_DET.
    */
   static auto clear_stop_detected() noexcept -> void { read_to_clear_(hw().clr_stop_det); }

   // ------------------------------------------------------------------------------------
   // DMA
   // ------------------------------------------------------------------------------------

   /**
    * @brief Enables the TX and RX DMA requests.
    */
   static auto enable_dma() noexcept -> void
   {
      atomic_register_set(hw().dma_cr, I2C_IC_DMA_CR_TDMAE_BITS | I2C_IC_DMA_CR_RDMAE_BITS);
   }

   /**
    * @brief Disables the TX and RX DMA requests.
    */
   static auto disable_dma() noexcept -> void
   {
      atomic_register_clear(hw().dma_cr, I2C_IC_DMA_CR_TDMAE_BITS | I2C_IC_DMA_CR_RDMAE_BITS);
   }

private:
   // ------------------------------------------------------------------------------------
   // Data command
   // ------------------------------------------------------------------------------------

   // Builds the data command.
   [[nodiscard]] static constexpr auto
   build_data_command_(DataCommandArgs data_command_args) noexcept -> std::uint32_t
   {
      auto bit_if = [](bool cond, std::uint32_t index)
      { return set_bits_if<std::uint32_t>(0, cond, index); };

      return bit_if(data_command_args.restart, I2C_IC_DATA_CMD_RESTART_MSB) |
             bit_if(data_command_args.stop, I2C_IC_DATA_CMD_STOP_MSB) |
             bit_if(data_command_args.is_read, I2C_IC_DATA_CMD_CMD_MSB) |
             static_cast<std::uint32_t>(data_command_args.data);
   }

   // ------------------------------------------------------------------------------------
   // Misc.
   // ------------------------------------------------------------------------------------

   // The IC_CLR_* registers clear their flag when read, and always read as 0.
   static auto read_to_clear_(io_ro_32 const& reg) noexcept -> void
   {
      [[maybe_unused]] const auto value = reg;
   }
};

} // namespace ptl
