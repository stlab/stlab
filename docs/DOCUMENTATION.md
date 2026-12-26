# Documentation in this repository

## API reference (authoritative)

- Edit **Doxygen comments** in `include/stlab/**/*.hpp` (`@file`, `@defgroup`, `///`, etc.).
- Build locally: `cmake --preset=docs` then `cmake --build --preset=docs` → `build/docs/html/`.
- Doxygen config: [`docs/Doxyfile.in`](Doxyfile.in) (synced with [cpp-library](https://github.com/stlab/cpp-library) `templates/Doxyfile.in`) plus [`docs/Doxyfile.stlab`](Doxyfile.stlab) (merged at configure time by [`cmake/StlabDocs.cmake`](../cmake/StlabDocs.cmake)).
- Doxygen-only INPUT: [`docs/doxygen/mainpage.dox`](doxygen/mainpage.dox) (`@mainpage` and directory-level `@defgroup` definitions). Keep documentation-only content in `.dox` files so it is not presented as an includable header.

STLab documents its retained futures, channels, await helpers, serial queues,
and general utilities only. Execution contracts and canonical API groups belong
to the separate `stlab-execution` package. Build its
`docs` preset for a standalone local reference; there is no published execution
documentation endpoint yet. Do not add execution headers or implementation
sources to STLab's Doxygen INPUT to restore old links. To build against local dependency
checkouts, use the typed CPM source overrides described in the root README.

Relaxed Doxygen warnings are on by default (`STLAB_DOXYGEN_RELAXED_WARNINGS=ON`) until undocumented symbols are cleaned up; set `-DSTLAB_DOXYGEN_RELAXED_WARNINGS=OFF` for cpp-library-strict `WARN_AS_ERROR` builds.

## Publishing

The `docs` job in [`.github/workflows/stlab.yml`](../.github/workflows/stlab.yml), taken from
[cpp-library](https://github.com/stlab/cpp-library)'s CI template, builds the `docs` preset and
deploys `build/docs/html/` to this repository's GitHub Pages project site,
[stlab.cc/stlab/](https://stlab.cc/stlab/), when a GitHub Release is published. The `doxygen`
job in the same workflow builds the reference on every pull request and push to `main`.

The [stlab.cc](https://stlab.cc) Jekyll site (blog, release table, about page) lives in
[stlab/stlab.github.io](https://github.com/stlab/stlab.github.io). It links to the API reference
at `/stlab/` and redirects the former `/doxygen/` URLs there.

## Historical note

Documentation was previously maintained with [Hyde](https://github.com/adobe/hyde) under `docs/libraries/` and, after Hyde 2.0, `docs/include/stlab/`. That tree was removed once comments were migrated into headers. From 2022 until the API reference moved to the project site, the Jekyll site was also built from this `docs/` directory with the Doxygen HTML merged under `/doxygen/`.