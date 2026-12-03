# Working on FosiOS

FosiOS follows the same rules as the echopod engine it builds on.

## Code

- No comments in any code: C, CMake or Python. Names and small functions carry the intent; prose belongs in `docs/`. `engine/tools/check_no_comments.py .` checks it.
- Names:

  | Kind | Style | Example |
  |---|---|---|
  | Types | `PascalCase` | `WheelSpeed`, `Palette` |
  | Functions and variables | `snake_case`; public functions prefixed with the module | `palette_of`, `home_step` |
  | Constants and enum values | `UPPER_SNAKE_CASE`, prefixed | `PALETTE_PAPER` |
  | Files | `snake_case`, named after the module | `palette.c` |

- Functions do one thing, stay short (aim for under 20 lines) and take at most 4 parameters; group more into a struct.
- Pass small value types by value and larger ones by pointer; `const` wherever data is read-only.
- No heap. Static screen instances. No mutable globals outside the composition root (`src/fosios/app.c`).
- Each module exposes only its `include/<module>/` folder; CMake targets decide who may include what.
- `.clang-format` (the engine's) defines formatting. Warnings are errors (the engine's `echo_options`).
- Input timing, Radio and loudness-ring logic have unit tests in `tests/`; test names describe the behaviour.

## Engine

- `engine/` is a private copy of echopod (a squashed git subtree of this repository's `engine-line` branch: echopod's history plus FosiOS's own engine hooks). FosiOS is a surprise: nothing about it goes into the public echopod repository, not its name, its features or its hooks.
- Where engine changes go:
  - **General fixes** that help EchoPod too go into public echopod first, worded without FosiOS. `tools/update_engine.sh` then merges echopod main into `engine-line` and pulls it into `engine/`.
  - **FosiOS-only hooks** go onto `engine-line` (clone it, commit with tests, push), then `git subtree pull --prefix engine origin engine-line --squash`.
  - Don't edit `engine/` directly in FosiOS commits; the next subtree pull would fight it.
- echopod's Echo Mini build must not pay for FosiOS: check its release code window when a hook lands.

## Commits and pull requests

- Commit subjects start with `feat:`, `fix:`, `docs:`, `test:` or `chore:` and say what changes for the player or the project.
- No co-author or tool attribution lines.
- CI (`.github/workflows/ci.yml`) must pass: formatting, no comments, the simulator and its tests, and the Neo firmware.
