/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <iterator>

namespace ptl
{

struct NullOutputIterator
{
   using iterator_category = std::output_iterator_tag;
   using value_type = void;
   using difference_type = std::ptrdiff_t;
   using pointer = void;
   using reference = void;

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator*() noexcept -> NullOutputIterator& { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator++() noexcept -> NullOutputIterator& { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator++(int) noexcept -> NullOutputIterator { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator=(auto&&) noexcept -> NullOutputIterator& { return *this; }
};

inline constinit auto null_inserter = NullOutputIterator{};
} // namespace ptl
