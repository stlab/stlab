---
title: "Progress Header Private Namespace Isolation"
entity_type: pattern
confidence: 0.98
created: 2027-01-02T04:41:01Z
last_accessed: 2027-01-02T04:41:01Z
last_reinforced: 2027-01-02T04:41:01Z
access_count: 1
sources:
  - "include/stlab/concurrency/progress.hpp:24-26"
  - "include/stlab/concurrency/future.hpp:1911"
tags: ["progress", "headers", "namespaces", "inline-version", "future"]
tier: knowledge
source: Verified public-header composition failure, private namespace repair, regression build, strict header lint, and whole-change review for issue #623.
---

# Progress Header Private Namespace Isolation

# Progress Header Private Namespace Isolation

Keep progress helpers in `stlab::progress_detail`, not an unversioned `stlab::detail` (`include/stlab/concurrency/progress.hpp:24-26`). Futures have a versioned `detail` namespace exposed through STLab's inline version namespace. Adding another `stlab::detail` makes qualified detail lookup ambiguous when progress and future headers are included together, including the coroutine_traits definitions (`include/stlab/concurrency/future.hpp:1911`).

Preserve the existing public `stlab::progress_tracker` name and isolate only its private helpers. Do not introduce a new public version namespace merely to repair this composition problem. The utility test suite includes progress alongside future-based helpers and therefore protects header composition; the original combination produced MSVC ambiguity errors before the helper namespace was isolated.
