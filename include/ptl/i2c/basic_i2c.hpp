/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/i2c/i2c_enums.hpp"
#include "ptl/register/address.hpp"
#include "ptl/register/atomic.hpp"

#include <hardware/structs/i2c.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <pico/platform/common.h>

namespace ptl
{

/**
 * @brief Register-level interface to an I2C (DW_apb_i2c) block.
 *
 * All members are static. This holds the pieces shared by controller and peripheral modes, and
 * touches only the I2C registers; it does no transfers itself. Anything controller-only, or that
 * needs another block such as RESETS, the clocks or the timer, belongs in a derived class such as
 * I2c. RP2040 and RP2350 use the same I2C block.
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

   /**
    * @brief Gets the base address of the I2C register block.
    * @return The base address.
    */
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
   // Control (IC_CON)
   // ------------------------------------------------------------------------------------

   /**
    * @brief The IC_CON bits that controller and peripheral modes share.
    *
    * - Fast-mode speed. Its timing registers (FS_SCL_HCNT, FS_SCL_LCNT and FS_SPKLEN) are the ones
    *   used for every rate, including standard mode and fast-mode plus.
    * - TX_EMPTY_CTRL, so TX_EMPTY rises once the last byte has left the shift register rather than
    *   as soon as the TX FIFO reaches its threshold.
    */
   static constexpr auto shared_control_bits =
      std::uint32_t{(I2C_IC_CON_SPEED_VALUE_FAST << I2C_IC_CON_SPEED_LSB) |
                    I2C_IC_CON_TX_EMPTY_CTRL_BITS};

   /**
    * @brief Writes IC_CON: the shared bits plus the bits for one role.
    *
    * The whole register is replaced, so any IC_CON bit not in shared_control_bits or role_bits is
    * cleared, including MASTER_MODE and IC_SLAVE_DISABLE. Call set_mode() afterwards to select the
    * role.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param role_bits The controller- or peripheral-specific IC_CON bits.
    */
   static auto set_control(std::uint32_t role_bits) noexcept -> void
   {
      hw().con = shared_control_bits | role_bits;
   }

   /**
    * @brief Gets the IC_CON register.
    * @return The IC_CON bits.
    */
   [[nodiscard]] static auto control() noexcept -> std::uint32_t { return hw().con; }

   /**
    * @brief Sets the role the block plays on the bus.
    *
    * Sets or clears MASTER_MODE and IC_SLAVE_DISABLE in IC_CON together, so exactly one role is
    * active: both set for a controller, both clear for a peripheral. The other IC_CON bits are
    * kept.
    *
    * The block must be disabled; writes while enabled are ignored by the hardware.
    *
    * @param mode The role.
    */
   static auto set_mode(I2cMode mode) noexcept -> void
   {
      constexpr auto role_mask = I2C_IC_CON_MASTER_MODE_BITS | I2C_IC_CON_IC_SLAVE_DISABLE_BITS;
      write_register_masked(hw().con, (mode == I2cMode::controller) ? role_mask : 0u, role_mask);
   }

   /**
    * @brief Gets the role the block is configured for.
    *
    * Reads the MASTER_MODE bit in IC_CON. IC_SLAVE_DISABLE is expected to match it: set for a
    * controller, clear for a peripheral.
    *
    * @return I2cMode::controller if MASTER_MODE is set, otherwise I2cMode::peripheral.
    */
   [[nodiscard]] static auto mode() noexcept -> I2cMode
   {
      return (hw().con & I2C_IC_CON_MASTER_MODE_BITS) ? I2cMode::controller
                                                      : I2cMode::peripheral;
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

   /**
    * @brief Sets the TX FIFO threshold.
    *
    * TX_EMPTY rises while the TX FIFO holds this many entries or fewer (with TX_EMPTY_CTRL set,
    * only once the last byte has also left the shift register). Can be changed while enabled.
    *
    * @param level The threshold, from 0 to hardware_buffer_capacity - 1. Larger values are
    * clamped.
    */
   static auto set_transmit_threshold(std::size_t level) noexcept -> void
   {
      hw().tx_tl = static_cast<std::uint32_t>(std::min(level, hardware_buffer_capacity - 1));
   }

   /**
    * @brief Gets the TX FIFO threshold.
    * @return The threshold. TX_EMPTY rises at this many entries or fewer.
    */
   [[nodiscard]] static auto transmit_threshold() noexcept -> std::size_t { return hw().tx_tl; }

   /**
    * @brief Sets the RX FIFO threshold.
    *
    * RX_FULL rises once the RX FIFO holds more than this many entries, so 0 raises it on the first
    * byte. Can be changed while enabled.
    *
    * @param level The threshold, from 0 to hardware_buffer_capacity - 1. Larger values are
    * clamped.
    */
   static auto set_receive_threshold(std::size_t level) noexcept -> void
   {
      hw().rx_tl = static_cast<std::uint32_t>(std::min(level, hardware_buffer_capacity - 1));
   }

   /**
    * @brief Gets the RX FIFO threshold.
    * @return The threshold. RX_FULL rises above this many entries.
    */
   [[nodiscard]] static auto receive_threshold() noexcept -> std::size_t { return hw().rx_tl; }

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
   // Interrupts
   //
   // All the sources are ORed into the block's interrupt line, I2c::irq. Install a handler on
   // that line with ptl::Irq, then enable the sources here.
   //
   // Unlike the UART and SPI, most sources are enabled at reset (IC_INTR_MASK is 0x8ff).
   // I2c::init() disables them all; call disable_interrupts(I2cInterrupt::all) yourself when
   // using BasicI2c directly.
   //
   // receive and transmit follow the FIFO thresholds (set_receive_threshold(),
   // set_transmit_threshold()) and clear themselves once the FIFO is read or filled. transmit
   // stays raised while the TX FIFO is at or below its threshold, so enable it only while there
   // are commands to queue. Every other source stays raised until clear_interrupts() clears it.
   //
   // I2c's blocking transfers (write_until(), read_until() and the rest) poll the raw status for
   // abort and stop_detected and clear them themselves. Do not clear those sources from a
   // handler while one of those transfers is running; use interrupts for transfers driven by the
   // handler, or for peripheral mode.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Lets interrupt sources raise the block's interrupt line.
    * @param sources The sources to enable. Others keep their state.
    */
   static auto enable_interrupts(I2cInterrupt sources) noexcept -> void
   {
      atomic_register_set(hw().intr_mask, std::to_underlying(sources));
   }

   /**
    * @brief Stops interrupt sources from raising the block's interrupt line.
    * @param sources The sources to disable. Others keep their state.
    */
   static auto disable_interrupts(I2cInterrupt sources) noexcept -> void
   {
      atomic_register_clear(hw().intr_mask, std::to_underlying(sources));
   }

   /**
    * @brief Gets the enabled interrupt sources.
    * @return The sources set in IC_INTR_MASK.
    */
   [[nodiscard]] static auto enabled_interrupts() noexcept -> I2cInterrupt
   {
      return static_cast<I2cInterrupt>(hw().intr_mask & std::to_underlying(I2cInterrupt::all));
   }

   /**
    * @brief Gets the enabled sources that are raised now, which are what is raising the line.
    * @return The sources set in IC_INTR_STAT.
    */
   [[nodiscard]] static auto pending_interrupts() noexcept -> I2cInterrupt
   {
      return static_cast<I2cInterrupt>(hw().intr_stat & std::to_underlying(I2cInterrupt::all));
   }

   /**
    * @brief Clears interrupt sources.
    *
    * Each source has its own read-to-clear register, and only those named are read. receive and
    * transmit cannot be cleared this way, so they are ignored. Clearing abort also clears
    * abort_source() and releases the TX FIFO, as clear_abort() does.
    *
    * @param sources The sources to clear.
    */
   static auto clear_interrupts(I2cInterrupt sources) noexcept -> void
   {
      const auto has = [sources](I2cInterrupt source)
      { return (sources & source) != I2cInterrupt::none; };

      if (has(I2cInterrupt::receive_underflow))
      {
         read_to_clear_(hw().clr_rx_under);
      }
      if (has(I2cInterrupt::receive_overflow))
      {
         read_to_clear_(hw().clr_rx_over);
      }
      if (has(I2cInterrupt::transmit_overflow))
      {
         read_to_clear_(hw().clr_tx_over);
      }
      if (has(I2cInterrupt::read_request))
      {
         read_to_clear_(hw().clr_rd_req);
      }
      if (has(I2cInterrupt::abort))
      {
         read_to_clear_(hw().clr_tx_abrt);
      }
      if (has(I2cInterrupt::receive_done))
      {
         read_to_clear_(hw().clr_rx_done);
      }
      if (has(I2cInterrupt::activity))
      {
         read_to_clear_(hw().clr_activity);
      }
      if (has(I2cInterrupt::stop_detected))
      {
         read_to_clear_(hw().clr_stop_det);
      }
      if (has(I2cInterrupt::start_detected))
      {
         read_to_clear_(hw().clr_start_det);
      }
      if (has(I2cInterrupt::general_call))
      {
         read_to_clear_(hw().clr_gen_call);
      }
      if (has(I2cInterrupt::restart_detected))
      {
         read_to_clear_(hw().clr_restart_det);
      }
   }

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

   /**
    * @brief Checks whether the TX and RX DMA requests are enabled.
    * @return True if both the TDMAE and RDMAE bits are set.
    */
   [[nodiscard]] static auto dma_enabled() noexcept -> bool
   {
      constexpr auto mask = I2C_IC_DMA_CR_TDMAE_BITS | I2C_IC_DMA_CR_RDMAE_BITS;
      return (hw().dma_cr & mask) == mask;
   }

private:
   // The IC_CLR_* registers clear their flag when read, and always read as 0.
   static auto read_to_clear_(io_ro_32 const& reg) noexcept -> void
   {
      [[maybe_unused]] const auto value = reg;
   }
};

/// Aliases for the register-level interface of each I2c instance.
using BasicI2c0 = BasicI2c<I2cHardwareAddress_v<0>>;
using BasicI2c1 = BasicI2c<I2cHardwareAddress_v<1>>;

} // namespace ptl
