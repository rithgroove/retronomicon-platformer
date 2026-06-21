# Repository Guidelines

## Project Structure & Module Organization

`retronomicon-platformer` is a small C++17 platformer module for Retronomicon. Public headers are in `include/retronomicon-platformer/`, and implementations are in `src/lib/`. The current module centers on `physics/platformer_physics_system`. `init.sh` contains historical setup notes, and `clean.sh` removes the local `external/` directory.

## Build, Test, and Development Commands

This repository is normally consumed from the parent workspace rather than built alone.

- From the workspace root, run `./build-sandbox.sh` to build the integrated project.
- From the workspace root, run `./play.sh` to launch the sandbox.
- In this repository, `./clean.sh` removes `external/` if local dependency experiments were created.

Do not rely on `init.sh` for a complete standalone setup without checking it first; most dependency clone commands are commented out.

## Coding Style & Naming Conventions

Use C++17 and match the base engine style. Files use lowercase snake case, for example `platformer_physics_system.cpp`. Types use PascalCase and functions or variables use lower camelCase. Keep headers and source paths aligned so `include/retronomicon-platformer/lib/...` mirrors `src/lib/...`.

## Testing Guidelines

No tests are currently present in this module. Add focused Catch2 tests through the workspace when changing collision, gravity, movement, or physics integration behavior. Name test files `test_*.cpp` and document sandbox scenarios used for manual verification.

## Commit & Pull Request Guidelines

Use concise, imperative commit messages such as `add platformer physics` or `fix jump velocity`. PRs should describe the gameplay behavior, include build commands run, and mention any demo asset or sandbox changes needed to reproduce the result.
