# Aster development

The product specification is `GameEngineDoc.md`. The engine name is **Aster**.
The user selected `https://github.com/NeightUp/Aster` as the repository; this
supersedes the example remote in the original specification.

## Working scope

- Work inside this workspace. Do not inspect or copy code from other local projects.
- External upstream documentation and libraries are allowed. Keep downloaded tools
  under `.tools/`; do not commit binaries, generated builds, or caches.
- Preserve the specification. Track delivered features and limitations in
  `docs/Architecture.md`, without describing planned systems as implemented.
- Continue autonomously toward the full specification across milestones. The user
  authorizes workspace-local dependencies/tools, implementation, debugging,
  tests, review, documentation, commits and pushes. Stop for user intervention only
  for an unresolved blocker, required permissions/system installation, required
  manual graphics/hardware validation, or a significant unresolved design choice.

## Implementation

- Use C++20 and CMake. Core engine code belongs in `Aster/src/Aster/` and compiles
  into the static `Aster` library. Keep editor dependencies out of the runtime core.
- `AsterGraphics` isolates GLFW/NVRHI/Vulkan. `AsterEditorCore` owns the shared
  transactional document model. Headless tooling must use that model rather than
  bypass validation/history. Select entities by UUID across document replacement.
- Live agent commands run through `AgentController` on the editor thread. Keep
  transport workers away from scene data, require revision preconditions for
  mutations, and reject agent writes during GUI gestures. Agent networking is
  opt-in, authenticated and loopback-only. UUID revisions are not security tokens;
  callers supply fresh cryptographically random authentication tokens.
- Follow Hazel naming: PascalCase types/functions/files/public data, camelCase
  parameters/locals, `m_PascalCase` private fields, `s_PascalCase` static fields,
  `ASTER_` macro prefix. Use tabs and Allman braces; `.clang-format` is authoritative.
- Use RAII for resource ownership. Document lifetime and threading contracts.
  Public validation must work in Release, without relying on assertions.
- Scene access is single-threaded. Entity handles are opaque process-local values;
  never serialize their identities or store raw scene pointers in them.
- Components must have nonthrowing destructors. Constructors/destructors must not
  reenter the owning scene. References expire on component removal, entity
  destruction, or scene destruction. Do not cache them across those operations.
- New third-party dependencies need immutable version pins, license review, and
  a clear module boundary. Selected stack: GLFW, NVRHI/Vulkan, GLM, miniaudio, Lua.
  Physics uses pinned Jolt 5.7.0 behind the headless PhysicsWorld adapter. Do not
  substitute a different renderer silently.
- Lua 5.5.1 is compiled as C++ for exception unwinding. Its adapter includes lua.h
  directly with matching C++ linkage. Keep allocating Lua calls protected, and
  do not catch and swallow Lua's internal exception in host API dispatch.

## Validation and review

- Read `.agents/skills/aster-development/SKILL.md` for engine changes.
- Add behavioral tests for new functionality, error handling and ownership.
  Extend the validation scene as actual engine components and APIs arrive.
- Run Debug and Release configure/build/CTest. On this Windows workspace use
  `./tools/Build.ps1` and `./tools/Build.ps1 -Preset release`. Standard CMake presets
  work with an independently configured toolchain.
- Run the sanitizer preset on supported Linux/macOS toolchains. GPU-dependent
  tests must be explicit; headless passes do not establish renderer correctness.
- Before committing, review the entire diff for correctness, naming, ownership,
  missing tests, and scope; run `git diff --check`. Record actual check outcomes
  and platform limitations. Never claim CI passed until its result is observed.
- Commit and push tested work to the user-selected remote. Do not force-push,
  overwrite remote history, or invent an author identity if Git has none configured.
