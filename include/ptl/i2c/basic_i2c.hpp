/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/register/atomic.hpp"

#include <hardware/structs/i2c.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <pico/platform/common.h>

namespace ptl
{

/**
 * @brief Register-level interface to an I2C (DW_apb_i2c) block.
 *
 * All members are static. This holds the pieces shared by controller and target modes, and touches
 * only the I2C registers; it does no transfers itself. Anything controller-only, or that needs
 * another block such as RESETS, the clocks or the timer, belongs in a derived class such as I2c.
 * RP2040 and RP2350 use the same I2C block.
 *
 * @tparam Address The base address of the I2C register block.
 */
template <std::uintptr_t Address>
class BasicI2c
{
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

   // ------------------------------------------------------------------------------------
   // Spike filter and SDA hold
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the longest spike on SCL or SDA that the input filter removes.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param cycles The spike length in cycles of the clock that drives the I2C block.
    */
   static auto set_spike_filter(std::uint32_t cycles) noexcept -> void { hw().fs_spklen = cycles; }

   /**
    * @brief Gets the longest spike on SCL or SDA that the input filter removes.
    * @return The spike length in cycles of the clock that drives the I2C block.
    */
   [[nodiscard]] static auto spike_filter() noexcept -> std::uint32_t { return hw().fs_spklen; }

   /**
    * @brief Sets how long SDA is held after SCL falls when transmitting.
    *
    * Only the transmit hold is changed; the receive hold in the same register is kept.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param cycles The hold time in cycles of the clock that drives the I2C block.
    */
   static auto set_transmit_hold(std::uint32_t cycles) noexcept -> void
   {
      write_register_masked(
         hw().sda_hold, cycles << I2C_IC_SDA_HOLD_IC_SDA_TX_HOLD_LSB,
         I2C_IC_SDA_HOLD_IC_SDA_TX_HOLD_BITS);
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
   // The IC_CLR_* registers clear their flag when read, and always read as 0.
   static auto read_to_clear_(io_ro_32 const& reg) noexcept -> void
   {
      [[maybe_unused]] const auto value = reg;
   }
};

} // namespace ptl
