---
name: aster-development
description: Implement and validate Aster engine modules, scene components, and editor/runtime integration in this repository.
---

# Aster engine development

Read `AGENTS.md` and `docs/Architecture.md` before modifying a module. The original
feature requirements are in `GameEngineDoc.md`; the current implementation is
smaller and must remain clearly distinguished from the roadmap.

For scene changes, preserve cross-scene rejection, non-reused process-local entity
identities, component reference stability across insertions, and the documented
exception behavior. `GetEntities()` returns a creation-ordered snapshot: systems
must recheck `IsAlive` when earlier callbacks may destroy a later entity.
Component callbacks must not reenter the scene during construction/destruction.

Keep platform/GPU adapters separate from scene data so scene tests can run without
a window, GPU, audio device, or network. A new graphics feature needs both
deterministic CPU tests where applicable and a real GPU integration check before
claiming it works. Extend `Tests/ValidationScene.cpp` with each delivered engine
component; do not add placeholder components solely to suggest feature coverage.

On Windows, `tools/Build.ps1` uses the checksum-verified workspace toolchain.
Run both supported presets and inspect failures. With another configured
toolchain, use `cmake --preset debug`, `cmake --build --preset debug`, and
`ctest --preset debug`; repeat with `release`. Use `sanitized` on Linux/macOS.
Format modified C++ using `.clang-format`. Review the diff and test results before
committing. Report untested platforms and unfinished subsystems explicitly.
