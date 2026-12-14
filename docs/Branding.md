# Editor branding and Windows launch behavior

The checked-in [AsterMark.svg](../Editor/Resources/Branding/AsterMark.svg) is an
original **draft**, not an approved logo. It follows the requested geometric A
and asterisk direction and the editor's graphite/cool-blue palette. Approval of
final artwork remains separate from the resource plumbing.

`tools/GenerateEditorBranding.py` is a Python-standard-library build tool. One
SVG produces the executable ICO (16/20/24/32/40/48/64/128/256 pixels), a 256-pixel
PNG preview, immutable 64-pixel RGBA window-icon data and polygon data for the
ImGui wordmark. Generated binaries and headers stay under the build directory;
only the vector source and tool are committed. The editor also copies reviewable
SVG/PNG/ICO files into `EditorResources/Branding` beside its executable.

Replace the SVG source and rebuild to replace all uses together. The deliberately
bounded SVG subset supports a 128-square viewBox, an opaque rounded background
rectangle and up to eight simple polygons with at most 32 vertices each. Colors
are opaque `#RRGGBB`; scripts, external images, transforms, paths, self-intersecting
polygons and other features are rejected. Approved curved artwork must first be
converted to this polygon form or the reviewed build-tool adapter extended; it
must not silently render a partial logo. The SVG title/description should identify
the eventual approved version.

Windows embeds a stable `RT_GROUP_ICON` resource 101. Standard shortcuts targeting
`AsterEditor.exe` inherit its first icon; an explicit shortcut icon location can
use that executable at index 0. GLFW copies the same mark into the editor's window
and taskbar icons. The toolbar/About wordmark uses the same geometry. No shortcut
or installation is written to the user's Desktop. Other platforms receive the
ImGui wordmark; platform window/bundle icon integration is additional work.

On Windows, the editor uses the GUI subsystem for ordinary launches. To show
diagnostics interactively, launch `AsterEditor.exe --console`. It attaches to the
parent console when possible or creates its own. Existing consoles are never
hidden or closed. Captured stdout/stderr pipes and redirected files retain their
destinations, including explicit NUL suppression; a fully redirected launch does
not create an empty console, even
with `--console`. With partial redirection, missing streams use the console while
the existing pipe/file is preserved. The guard flushes diagnostics; the process
retains its console association through CRT teardown and Windows detaches it at
process exit. Detaching earlier would invalidate handles still used during exit.

All argument parsing, exit codes, Unicode Windows arguments, opt-in agent output
and shutdown diagnostics still use the existing CLI channels. Startup/fatal errors
also receive a Windows error dialog when no console or redirected output can show
them; captured launches do not open that dialog. `--console` is accepted as a
no-op on other platforms. Runtime games and `AsterSceneTool` keep their existing
entry points and console behavior.
