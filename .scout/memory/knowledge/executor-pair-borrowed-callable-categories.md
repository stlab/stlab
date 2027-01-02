---
title: "Executor Pair Borrowed Callable Categories"
entity_type: pattern
confidence: 0.98
created: 2027-01-02T04:17:06Z
last_accessed: 2027-01-02T04:17:06Z
last_reinforced: 2027-01-02T04:17:06Z
access_count: 1
sources:
  - "include/stlab/concurrency/future.hpp:1009-1011"
  - "include/stlab/concurrency/future.hpp:1049-1051"
  - "include/stlab/concurrency/future.hpp:1076-1078"
  - "include/stlab/concurrency/future.hpp:1107-1109"
  - "include/stlab/concurrency/future.hpp:1254-1256"
  - "include/stlab/concurrency/future.hpp:1283-1285"
tags: ["execution", "future", "executor-task-pair", "borrowed-callable", "forwarding"]
tier: knowledge
source: Verified execution dependency aggregate, current STLab overloads, six public subcases, controlled mutation, and whole-change review for issue #623.
---

# Executor Pair Borrowed Callable Categories

# Executor Pair Borrowed Callable Categories

Execution's public `executor_task_pair<F>` stores `F` without decay. An lvalue supplied through `executor & callable` therefore creates a borrowed callable member. STLab's future pipe and recovery operators must preserve that member's expression category rather than forcibly moving its referent.

The six overloads bind the executor member before projecting the task from the rvalue pair, then use `std::forward<decltype(task)>(task)`: `include/stlab/concurrency/future.hpp:1009-1011,1049-1051,1076-1078,1107-1109,1254-1256,1283-1285`. This preserves owned callable consumption and borrowed callable copying without extra owners or allocations. Moving both members directly changes valid borrowed-callable behavior; repeatedly casting the whole pair also confuses move analysis.

The public `future_executor_pair_preserves_borrowed_callable` test covers all six overloads. A controlled substitution of `std::move(task)` in the const-lvalue pipe made the original callable report moved-from state, proving the test protects this coupling.
