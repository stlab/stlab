/*
    Copyright 2017 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

/**************************************************************************************************/

#ifndef STLAB_FUNCTIONAL_HPP
#define STLAB_FUNCTIONAL_HPP

/*! @file functional.hpp
 *  @brief Reference unwrapping and related functional helpers.
 */

/**************************************************************************************************/

#include <stlab/config.hpp>

#include <functional>
#include <type_traits>

/**************************************************************************************************/

// Keep the inline namespace macros; https://github.com/llvm/llvm-project/issues/256222.
// Remove this suppression when macro-aware fixes preserve the version namespace.
// NOLINTNEXTLINE(modernize-concat-nested-namespaces)
namespace stlab {
STLAB_VERSION_NAMESPACE_BEGIN()

/** @defgroup stlab_functional functional
 *  @brief Reference unwrapping and related functional helpers.
 *  @{
 */

/**************************************************************************************************/

/// Type alias: `T`, or the referent type if `T` is `std::reference_wrapper<U>`.
template <class T>
struct unwrap_reference {
    using type = T;
};

template <class T>
struct unwrap_reference<std::reference_wrapper<T>> {
    using type = T;
};

template <class T>
using unwrap_reference_t = typename unwrap_reference<T>::type;

/**************************************************************************************************/

template <class T>
struct is_reference_wrapper : std::false_type {};
template <class T>
struct is_reference_wrapper<std::reference_wrapper<T>> : std::true_type {};

template <class T>
constexpr bool is_reference_wrapper_v = is_reference_wrapper<T>::value;

/**************************************************************************************************/

/// @brief Unwraps `val`, forwarding through `std::reference_wrapper` when present.
template <typename T>
auto unwrap(T& val) -> T& {
    return val;
}

/// Returns a reference to `val`.
template <typename T>
auto unwrap(const T& val) -> const T& {
    // The returned borrow must not outlive the argument.
    // NOLINTNEXTLINE(bugprone-return-const-ref-from-parameter)
    return val;
}

template <typename T>
auto unwrap(std::reference_wrapper<T>& val) -> T& {
    return val.get();
}

template <typename T>
auto unwrap(const std::reference_wrapper<T>& val) -> const T& {
    return val.get();
}

/**************************************************************************************************/

/** @} */

STLAB_VERSION_NAMESPACE_END()
} // namespace stlab

/**************************************************************************************************/

#endif

/**************************************************************************************************/
