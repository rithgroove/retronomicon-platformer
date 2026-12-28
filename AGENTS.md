# Repository Guidelines

## Project Structure & Module Organization

`retronomicon-platformer` is a C++17 platformer module for Retronomicon. Public headers are in `include/retronomicon/platformer/`, implementations in `src/` and Catch2 tests in `tests/`. Keep the rules free of windows, images, sound and key codes. `init.sh` and `clean.sh` are historical.

## Build, Test, and Development Commands

The parent workspace builds this repository. From the workspace root:

- `cmake -S . -B build-native`
- `cmake --build build-native --target retronomicon-platformer-tests` builds and runs the tests.

## Coding Style & Naming Conventions

Use C++17 and match the base engine style. Files use lowercase snake case, for example `platformer_physics_system.cpp`. Types use PascalCase and functions or variables use lower camelCase.

## Testing Guidelines

Add focused Catch2 tests when changing collision, gravity, movement, or physics integration behavior. Name test files `test_*.cpp`.

## Commit & Pull Request Guidelines

Use concise, imperative commit messages such as `add platformer physics` or `fix jump velocity`. PRs should describe the gameplay behavior, include build commands run, and mention any demo asset changes needed to reproduce the result.
