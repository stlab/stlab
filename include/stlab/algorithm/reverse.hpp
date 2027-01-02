/*
    Copyright 2013 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

#ifndef STLAB_LEGACY_ALGORITHM_REVERSE_HPP
#define STLAB_LEGACY_ALGORITHM_REVERSE_HPP

/// @file
/// Compatibility adapters; include stlab-algorithm's node_reverse.hpp or reverse_until.hpp
/// for node algorithms, and use C++20 ranges for value reversal.

#include <algorithm>
#include <stlab/algorithm/node_reverse.hpp>  // IWYU pragma: export
#include <stlab/algorithm/reverse_until.hpp> // IWYU pragma: export
#include <stlab/config.hpp>

// Keep the inline namespace macros; https://github.com/llvm/llvm-project/issues/256222.
// Remove this suppression when macro-aware fixes preserve the version namespace.
// NOLINTNEXTLINE(modernize-concat-nested-namespaces)
namespace stlab {
STLAB_VERSION_NAMESPACE_BEGIN()

/// Reverses the values in `range`.
///
/// - Complexity: Half the range length in swaps; constant auxiliary space.
template <class R>
[[deprecated("Use std::ranges::reverse.")]]
inline void reverse(R& range) {
    std::ranges::reverse(range);
}

/// Copies the reversed values of `range` to `result`.
///
/// - Complexity: Linear in the range length; constant auxiliary space.
template <class R, class O>
[[deprecated("Use std::ranges::reverse_copy; its .out member is the advanced output.")]]
inline void reverse_copy(R& range, O result) {
    std::ranges::reverse_copy(range, result);
}

/// Copies the reversed values of a const `range` to `result`.
///
/// - Complexity: Linear in the range length; constant auxiliary space.
template <class R, class O>
[[deprecated("Use std::ranges::reverse_copy; its .out member is the advanced output.")]]
inline void reverse_copy(const R& range, O result) {
    std::ranges::reverse_copy(range, result);
}

STLAB_VERSION_NAMESPACE_END()
} // namespace stlab

#endif
