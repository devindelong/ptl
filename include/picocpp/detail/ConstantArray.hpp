/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <cstddef>

namespace picocpp
{

namespace detail
{
template <typename T>
class ConstantArray
{
 public:
   constexpr explicit ConstantArray(std::size_t count, T value = {}) noexcept
       : value_{value}, count_{count}
   {
   }

   [[nodiscard]] constexpr auto operator[](this auto& self, std::size_t) noexcept -> auto&
   {
      return self.value_;
   }

   [[nodiscard]] constexpr auto size() const noexcept -> std::size_t { return count_; }
   [[nodiscard]] constexpr auto empty() const noexcept -> bool { return count_ == 0; }

 private:
   T value_;
   std::size_t count_;
};
} // namespace detail
} // namespace picocpp
