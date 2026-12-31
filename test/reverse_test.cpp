#include <stlab/algorithm/node_reverse.hpp>
#include <stlab/algorithm/reverse.hpp>
#include <stlab/forest.hpp>

#include <doctest/doctest.h>

#include <array>
#include <iterator>

TEST_CASE("range reverse and reverse_copy handle mutable and const ranges") {
    std::array values{1, 2, 3};
    stlab::reverse(values);
    CHECK(values == std::array{3, 2, 1});

    std::array<int, 3> output{};
    stlab::reverse_copy(values, output.begin());
    CHECK(output == std::array{1, 2, 3});

    const std::array input{4, 5, 6};
    stlab::reverse_copy(input, output.begin());
    CHECK(output == std::array{6, 5, 4});

    std::array<int, 0> empty{};
    stlab::reverse(empty);
    CHECK(empty.empty());
}

TEST_CASE("reverse_until returns the remaining middle range") {
    std::array values{1, 2, 3, 4, 5};
    auto remaining = stlab::reverse_until(values.begin(), values.begin() + 2, values.end());
    CHECK(values == std::array{5, 4, 3, 2, 1});
    CHECK(remaining.first == values.begin() + 2);
    CHECK(remaining.second == values.begin() + 3);

    std::array other{1, 2, 3, 4, 5};
    remaining = stlab::reverse_until(other.begin(), other.begin() + 3, other.end());
    CHECK(other == std::array{5, 4, 3, 2, 1});
    CHECK(remaining.first == other.begin() + 2);
    CHECK(remaining.second == other.begin() + 3);
}
