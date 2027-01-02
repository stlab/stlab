---
title: "Packaged Task Declared Argument Categories"
entity_type: pattern
confidence: 0.98
created: 2027-01-02T04:16:55Z
last_accessed: 2027-01-02T04:16:55Z
last_reinforced: 2027-01-02T04:16:55Z
access_count: 1
sources:
  - "include/stlab/concurrency/future.hpp:802-808"
tags: ["future", "package", "forwarding", "reference-categories"]
tier: knowledge
source: Verified source, public-interface RED/GREEN regression tests, and whole-change review for issue #623.
---

# Packaged Task Declared Argument Categories

# Packaged Task Declared Argument Categories

Forward packaged invocation arguments by the declared signature types: `std::forward<Args>(args)...` in `shared<F, R(Args...)>::operator()` (`include/stlab/concurrency/future.hpp:802-808`). Do not replace this with unconditional `std::move(args)...` or forwarding based only on an unrelated deduced type.

For a value parameter, signature-based forwarding preserves consumption. For `const T&`, it preserves the lvalue category; for `T&`, it permits mutation of the caller's argument. Unconditional moves selected the wrong const-reference overload and made valid mutable-reference packages fail compilation. The public cases `future_package_preserves_const_reference_argument_category` and `future_package_mutable_reference_updates_argument` in `test/future_tests.cpp` protect these distinct behaviors.
