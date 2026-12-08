# Foundation validation

Local checks on Windows, 2026-12-08, using LLVM-MinGW/Clang 23.1.7,
CMake 4.5.1, and Ninja 1.13.2:

| Check | Result |
| --- | --- |
| Debug configure and build, warnings as errors | Passed |
| Debug CTest suite | 23/23 passed |
| Release configure and build, warnings as errors | Passed |
| Release CTest suite | 23/23 passed |
| clang-format check | Passed |
| Git whitespace check | Passed |
| Windows tool bootstrap, download hashes and extraction | Passed |
| Linux/macOS and sanitizers | CI configured; results pending |

The behavioral suite covers scene/entity identity, invalid and foreign handles,
component creation/access/removal, duplicate insertion, exception recovery,
const access, move-only ownership, lifetime cleanup, stable component addresses,
ordered snapshots during mutation, and 10,000 create/destroy cycles. The validation
scene covers the currently implemented engine component (`TagComponent`).

Pre-commit review checked ownership and invalidation, release-mode error handling,
exception paths, naming/formatting, test coverage, build flags, tool isolation,
CI configuration, and consistency between documentation and delivered features.
Review adjustments kept warning policies private to Aster targets and aligned
pointer/reference/template formatting and static naming with the project style.

The project skill was reviewed for valid name/description frontmatter, scope,
working references, and complete instructions. The bundled Python skill validator
could not execute because the host Python lacks PyYAML; this is separate from
the successfully executed C++ build and tests.

These checks establish the local foundation only. They do not validate an editor,
GPU rendering, scripting, audio, physics, or game export, which are not implemented.
