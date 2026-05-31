/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include <hardware/clocks.h>
#include <hardware/gpio.h>
#include <hardware/pio.h>
#include <pico/error.h>
#include <pico/stdlib.h>

#include "megacode_tx.pio.h"

#include <cassert>
#include <cstdint>

namespace picocpp
{
class Megacode_transmitter
{
   constexpr static auto MEGACODE_MESSAGE_SIZE = std::uint32_t{24};
   constexpr static auto MEGACODE_FACILITY_SIZE = std::uint32_t{4};
   constexpr static auto MEGACODE_TRANSMITTER_SIZE = std::uint32_t{16};
   constexpr static auto MEGACODE_BUTTON_SIZE = std::uint32_t{3};

   // Bit 23: Start bit (always 1)
   constexpr static auto MEGACODE_START_BIT = std::uint32_t{1} << (MEGACODE_MESSAGE_SIZE - 1);

   constexpr static auto FACILITY_MASK = std::uint32_t{0XF};
   constexpr static auto TRANSMITTER_MASK = std::uint32_t{0XFFFF};
   constexpr static auto BUTTON_MASK = std::uint32_t{0X7};

 public:
   /**
    * @brief Constructs from required PIO components.
    *
    * @param pio PIO module.
    * @param state_machine State machine in the PIO module.
    * @param pin_number Mapped pin to the PIO.
    */
   Megacode_transmitter(PIO pio, std::uint32_t state_machine, std::uint32_t pin_number)
       : pio_{pio}, state_machine_{state_machine}, pin_number_(pin_number)
   {
      // Load the program into PIO memory
      auto offset = pio_add_program(pio, &megacode_tx_program);

      // Initialize the state machine
      megacode_tx_program_init(pio, state_machine, offset, pin_number);
   }

   /**
    * @brief Builds a 24-bit MegaCode.
    *
    * The bit layout is [start:1][facility:4][transmitter:16][button:3]
    *
    * Example code with facility=2, transmitter=9336, button=1
    * auto my_code = tx.make_code(2, 9336, 1);
    *
    * This builds the code 0x9123C1.
    *
    * @param facility Facility code.
    * @param transmitter Transmitter ID.
    * @param button Button identifer,
    */
   [[nodiscard]] static constexpr auto
   make_code(std::uint32_t facility, std::uint32_t transmitter, std::uint32_t button) noexcept
      -> std::uint32_t
   {
      auto code = std::uint32_t{MEGACODE_START_BIT};
      // Bits 22-19: Facility code (4 bits)
      code |= (facility & FACILITY_MASK) << (MEGACODE_TRANSMITTER_SIZE + MEGACODE_BUTTON_SIZE);
      // Bits 18-3: Transmitter TRANSMITTER (16 bits)
      code |= (transmitter & TRANSMITTER_MASK) << MEGACODE_BUTTON_SIZE;
      // Bits 2-0: Button TRANSMITTER (3 bits)
      code |= (button & BUTTON_MASK);

      return code;
   }

   /**
    * @brief Transmits the code through the PIO module.
    * @param code Code retuned from make_code();
    */
   auto transmit(std::uint32_t code) noexcept -> void
   {
      // Shift by 8 bits so that the lower 24 bits become the upper 24 bits for the PIO program.
      // This saves one instruction by not discarding 8 bits in the PIO program.
      pio_sm_put_blocking(pio_, state_machine_, code << 8);
   }

   /**
    * @brief Transmits the code through the PIO module.
    *
    * @param facility Facility code.
    * @param transmitter Transmitter ID.
    * @param button Button identifer,
    */
   auto transmit(std::uint32_t facility, std::uint32_t transmitter, std::uint32_t button) noexcept
      -> void
   {
      transmit(make_code(facility, transmitter, button));
   }

 private:
   // PIO module.
   PIO pio_;
   // State machine in the PIO module.
   std::uint32_t state_machine_;
   // The pin mapped to the PIO.
   std::uint32_t pin_number_;
};
} // namespace picocpp

int main()
{
   stdio_init_all();

   auto transmitter = picocpp::Megacode_transmitter(pio0, 0, 22);

   // Your 24-bit transmitter code
   // This should be the code from your actual transmitter
   auto my_code = picocpp::Megacode_transmitter::make_code(2, 9336, 1); // 0x9123C1;

   while (true)
   {
      transmitter.transmit(my_code);
      sleep_ms(10);
      transmitter.transmit(my_code);
      sleep_ms(1000);
   }
}
