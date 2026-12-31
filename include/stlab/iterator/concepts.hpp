#ifndef STLAB_LEGACY_ITERATOR_CONCEPTS_HPP
#define STLAB_LEGACY_ITERATOR_CONCEPTS_HPP

/// @file
/// @deprecated Include <stlab/iterator/node_concepts.hpp> and use C++20 concepts directly.
#include <stlab/iterator/node_concepts.hpp>

// Retained until these macros have shipped deprecated in a release.
#define STLAB_CONCEPT(x) STLAB_PRIVATE_CONCEPT_##x
#define STLAB_PRIVATE_CONCEPT_FORWARD_NODE_ITERATOR stlab::forward_node_iterator

#endif
