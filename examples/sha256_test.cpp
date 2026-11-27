/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include <pico/stdlib.h>

#include <cstdio>

// Hashes the FIPS 180-4 / NIST example messages on the SHA-256 accelerator and checks the
// digests, once a second. Output goes to USB stdio. The accelerator is only on RP2350; on other
// chips this just says so, once a second.

constexpr auto TIME_DELAY_MS = 1000;

#if PICO_RP2350

#include "ptl/sha256.hpp"

#include <array>
#include <cstdint>
#include <string_view>

using Sha256 = ptl::Sha256;

// Parses a 64-character hex digest at compile time.
consteval auto from_hex(std::string_view hex) -> Sha256::Digest
{
   auto nibble = [](char c) -> std::uint8_t
   { return static_cast<std::uint8_t>(c <= '9' ? c - '0' : c - 'a' + 10); };

   auto digest = Sha256::Digest{};
   for (auto i = std::size_t{0}; i < digest.size(); ++i)
   {
      digest[i] = static_cast<std::uint8_t>(nibble(hex[2 * i]) << 4 | nibble(hex[2 * i + 1]));
   }
   return digest;
}

struct TestVector
{
   char const* name;
   std::string_view message;
   Sha256::Digest expected;
};

constexpr auto two_block_message =
   std::string_view{"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"};

constexpr auto vectors = std::array{
   TestVector{
      "empty", "",
      from_hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
   TestVector{
      "abc", "abc", from_hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")},
   TestVector{
      "56 bytes", two_block_message,
      from_hex("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")},
};

auto print_result(char const* name, Sha256::Expected<Sha256::Digest> const& result,
                  Sha256::Digest const& expected) -> bool
{
   if (not result)
   {
      std::printf("%-22s FAIL (data lost)\n", name);
      return false;
   }

   const auto pass = *result == expected;
   std::printf("%-22s %s ", name, pass ? "pass" : "FAIL");
   for (auto byte : *result)
   {
      std::printf("%02x", byte);
   }
   std::printf("\n");
   return pass;
}

int main()
{
   stdio_init_all();
   Sha256::init();

   while (true)
   {
      auto passed = 0;
      auto total = 0;

      for (auto const& vector : vectors)
      {
         passed += print_result(vector.name, Sha256::hash(vector.message), vector.expected);
         ++total;
      }

      // The same 56-byte message in uneven pieces, so blocks are split across update() calls.
      {
         auto sha = Sha256{};
         sha.update(two_block_message.substr(0, 3));
         sha.update(two_block_message.substr(3, 50));
         sha.update(two_block_message.substr(53));
         passed += print_result("56 bytes in 3 pieces", sha.finish(), vectors[2].expected);
         ++total;
      }

      // One million 'a's, mostly as whole blocks, from an unaligned start.
      {
         static constexpr auto chunk = [] {
            auto a = std::array<char, 1001>{};
            a.fill('a');
            return a;
         }();
         auto sha = Sha256{};
         // 1 byte first, so every later chunk starts part-way through a block.
         sha.update(std::string_view{chunk.data(), 1});
         for (auto i = 0; i < 999; ++i)
         {
            sha.update(std::string_view{chunk.data() + 1, 1000});
         }
         sha.update(std::string_view{chunk.data(), 999});
         passed += print_result(
            "1,000,000 x 'a'", sha.finish(),
            from_hex("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
         ++total;
      }

      std::printf("%d/%d passed\n\n", passed, total);
      sleep_ms(TIME_DELAY_MS);
   }
}

#else

int main()
{
   stdio_init_all();

   while (true)
   {
      std::printf("The SHA-256 accelerator is only available on RP2350\n");
      sleep_ms(TIME_DELAY_MS);
   }
}

#endif
