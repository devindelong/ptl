/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/rf/MegacodeTransmitter.hpp"

#include <pico/stdlib.h>

#include <hardware/pio.h>

int main()
{
   stdio_init_all();

   auto transmitter = picocpp::MegacodeTransmitter(pio0, 0, 22);

   // Your 24-bit transmitter code
   // This should be the code from your actual transmitter
   auto my_code = picocpp::MegacodeTransmitter::make_code(2, 9336, 1); // 0x9123C1;

   while (true)
   {
      transmitter.transmit(my_code);
      sleep_ms(10);
      transmitter.transmit(my_code);
      sleep_ms(1000);
   }
}
