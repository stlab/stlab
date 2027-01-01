---
title: "Generated presets and regeneration-safe STLab extensions"
entity_type: decision
confidence: 0.99
created: 2026-12-31T23:05:08Z
last_accessed: 2026-12-31T23:05:08Z
last_reinforced: 2026-12-31T23:05:08Z
access_count: 1
sources:
  - "CMakeUserPresets.json:1-4"
  - "cmake/StlabPresets.json:1-8"
  - "cmake/StlabPresets.json:161-190"
  - "README.md:129-143"
tags: ["cmake", "cpp-library", "presets", "generation"]
tier: knowledge
---

# Generated presets and regeneration-safe STLab extensions

# Generated presets and regeneration-safe STLab extensions

Keep cpp-library's generated `CMakePresets.json`, `.clang-tidy`, and `.clang-format` authoritative; do not add STLab-specific overrides to files overwritten by the init preset. Preserve STLab platform and compatibility presets in `cmake/StlabPresets.json`. `CMakeUserPresets.json` includes that file, which includes the generated root presets so extensions can inherit upstream presets.

The customized docs/install configurations are `stlab-docs` and `stlab-install`; the unprefixed names retain toolkit defaults. `clang-tidy-win64` inherits the generated `clang-tidy` configuration and shares its build directory rather than maintaining a divergent Windows analyzer setup.

Sources: `CMakeUserPresets.json:1-4`; `cmake/StlabPresets.json:1-8,161-190`; `README.md:129-143`. This ownership arrangement was verified by force-init regenerating files without changing the client preset include chain.
