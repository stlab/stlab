# STLab API reference

This directory holds the Doxygen inputs for the STLab API reference, published by this
repository's GitHub Pages project site at [stlab.cc/stlab/](https://stlab.cc/stlab/)
(`https://stlab.github.io/stlab/`, served through the organization site's custom domain).

The [stlab.cc](https://stlab.cc) blog, release notes, and static pages are built from the
[stlab/stlab.github.io](https://github.com/stlab/stlab.github.io) repository.

## Build

From the repository root:

```bash
cmake --preset=docs
cmake --build --preset=docs
```

Open `build/docs/html/index.html` (preset `doxygen` writes to `build/doxygen/html`).
The `docs` job in [`.github/workflows/stlab.yml`](../.github/workflows/stlab.yml), taken from
[cpp-library](https://github.com/stlab/cpp-library)'s CI template, builds the same output and
deploys it when a GitHub Release is published.

Authoritative prose lives in `include/stlab/**/*.hpp` as Doxygen comments.
This reference covers only STLab-owned APIs. Tasks, executors, timers, thread
naming, and process lifecycle are documented by the unpublished execution
checkout's standalone `docs` preset; no execution site is assumed to exist.

See also [`DOCUMENTATION.md`](DOCUMENTATION.md).
