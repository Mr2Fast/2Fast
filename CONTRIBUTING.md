# Contributing to 2Fast

Thanks for helping out. This guide covers what fits the project and how to get a change merged.

## Scope

2Fast is a menu for **GTA VI story mode and FasterMP-style online sessions**. Contributions that bypass anti-cheat, hide the plugin from the game or change other players' state will be closed.

Good contributions include new story-mode and online options, fixes, controller support, performance work, tests and documentation.

## Before you start

- For anything larger than a small fix, open an issue first so we can agree on the approach.
- Read [building from source](documentation/building.md) to set up the build and tests.

## Code style

- C++20, built with MSVC at `/W4 /permissive-`. New code must build without warnings.
- Put code in the folder for its responsibility, as listed in the [project layout](documentation/building.md#project-layout). Tests mirror `src`.
- Use descriptive names and straightforward control flow so the code reads without comments. Add a comment only when the reason for a decision or a technical constraint cannot be seen from the code.
- Call game natives only from the script tick. Check every new native against the GTA VI 1.0.2.1 native map shipped with the VISE SDK.
- Every menu action must work on both keyboard and controller.
- Keep work out of the HUD callback where you can. Measure draw calls with the `layout` test when you change the overlay.

## Tests

- Run `ctest --test-dir build -C Release --output-on-failure` before opening a pull request. CI runs the same tests on every push and pull request.
- Add or extend an offline test for new behavior. The simulated game in `tests/gameplay/world.hpp` covers most natives 2Fast uses.
- If the change needs an in-game check, describe the steps you ran and what you saw, with your VISE version, game build, runner and input device.

## Pull requests

1. Fork the repository and create a branch from `main`.
2. Keep each pull request focused on one change.
3. Add a line under `## [Unreleased]` in [CHANGELOG.md](CHANGELOG.md), in the section that fits: Added, Changed, Fixed or Removed. Write it for players.
4. Update the docs in `documentation/` if behavior, controls or settings change.
5. Fill in the pull request template.

Maintainers handle version bumps and releases, as described in [releasing](documentation/releasing.md).

## License

By contributing, you agree that your contributions are licensed under the [MIT License](LICENSE).
