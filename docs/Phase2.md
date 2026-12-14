# Aster — Phase 2: Editor usability, polish and branding

The original Aster engine specification has reached conditional production acceptance. Preserve that stable foundation.

The next objective is to make Aster a comfortable, intuitive and visually cohesive development environment through practical editor improvements.

## 1. Fix gameplay keyboard focus

A user-tested issue has been discovered in BlockFall.

When playing inside the editor viewport, clicking the game allows one arrow-key input to reach gameplay. Subsequent arrow-key presses navigate and highlight editor interface controls instead. The user must repeatedly click the viewport to restore gameplay control.

Letter-based gameplay controls work consistently.

- Diagnose the interaction between ImGui keyboard navigation and gameplay input routing.
- Implement persistent, predictable gameplay focus.
- Prevent gameplay inputs from simultaneously navigating editor controls.
- Provide an intuitive mechanism to release gameplay focus.
- Correctly handle held keys, application focus loss, pause, stop and repeated input.
- Visually indicate when gameplay input is captured.
- Verify the fix using repeated real keyboard inputs, not exclusively synthetic simulation snapshots.
- Test BlockFall using both its arrow-key and letter-key controls.

## 2. Standard clipboard functionality

The Project file text field currently supports Ctrl+V, but right-clicking produces no context menu.

Implement standard text-editing context menus throughout the editor where applicable:

- Undo
- Cut
- Copy
- Paste
- Delete
- Select All

Respect read-only fields, text selections, clipboard contents and disabled states. Preserve existing keyboard shortcuts and Unicode support.

## 3. Project management

- Add a native file-selection dialog for opening Aster projects.
- Add a directory-selection dialog for project creation.
- Preserve manual path entry.
- Add a recent-projects list.
- Provide a simple startup screen with New Project, Open Project and recent projects.
- Preserve existing validation and unsaved-change protections.

## 4. Editor interface redesign

Develop a compact, professional interface using the existing ImGui infrastructure.

- Introduce conventional File, Edit, View, Project and Help menus.
- Consolidate project and playback controls into compact toolbars.
- Eliminate excessive unused vertical space.
- Make editor panels resizable, collapsible and dockable where practical.
- Integrate the asset browser and diagnostics console into the workspace.
- Add adjustable interface scaling.
- Preserve workspace layout persistence and reset functionality.
- Provide a compact status bar for engine state, graphics device and relevant diagnostics.

Use a cohesive dark graphite theme with restrained cool-blue accents.

## 5. Component inspector improvements

- Display attached components by default rather than presenting every possible component.
- Provide an Add Component menu.
- Support collapsible component sections.
- Improve property labels, field alignment, spacing and readability.
- Preserve validated transactions, undo/redo and component dependency rules.

## 6. Viewport usability

- Add an optional ground grid and world-origin indication.
- Add a camera orientation indicator.
- Improve transform tool presentation.
- Add conventional editor keyboard shortcuts where appropriate.
- Maintain a clear distinction between editor navigation and gameplay controls.

## 7. Branding and Windows application experience

The intended brand identity is a geometric, stylized capital A incorporating a star or asterisk element as a subtle reference to the A* pathfinding algorithm.

- Prepare application branding resources to accommodate the approved Aster logo.
- Support Windows executable, desktop shortcut, window and taskbar icons.
- Introduce a consistent editor wordmark and visual identity.
- Make the separate Windows console window optional during ordinary editor use while preserving diagnostic output and automated process testing.
- Retain existing CLI and headless workflows.

Do not compromise existing diagnostic capture merely to hide a console window.

## 8. Development requirements

Follow the existing AGENTS.md guidance and preserve all established engine functionality.

Prioritize functional usability issues before cosmetic changes. Implement improvements incrementally, using focused commits and appropriate regression tests.

Perform actual interactive visual and keyboard checks when possible. Run Debug and Release validation and verify the cross-platform CI matrix.

Keep editor-specific features separate from the standalone game runtime.

Do not undertake unrelated renderer, physics or engine rewrites as part of this phase. Defer major new gameplay systems to a separate development phase.

Mac publisher validation remains deferred. Document any remaining limitations.

The objective is a polished, reliable editor suitable for daily use by a human developer as well as AI agents.