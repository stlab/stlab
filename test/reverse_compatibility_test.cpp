#include <stlab/algorithm/reverse.hpp>

static_assert(requires(int* first, int* last) { stlab::unsafe::reverse_nodes(first, last); });
