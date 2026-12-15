# Editor branding and Windows launch behavior

The checked-in [AsterMark.svg](../Editor/Resources/Branding/AsterMark.svg) is the
current working **approved logo**, refined from the selected third Aster Orbit
concept. A geometric light-blue A surrounds a centered gold eight-point star;
a smooth blue orbit sweeps behind and in front of the A, with a pale-blue planet
at the upper-right. Slanted darker-blue lower bars remain visible behind the
orbit. Opaque flat colors replace glossy highlights, on a graphite rounded square.

`tools/GenerateEditorBranding.py` is a Python-standard-library build tool. One
SVG produces the executable ICO (16/20/24/32/40/48/64/128/256 pixels), a 256-pixel
PNG preview, immutable 64-pixel RGBA window-icon data and polygon data for the
ImGui wordmark. Generated binaries and headers stay under the build directory;
only the vector source and tool are committed. The editor also copies reviewable
SVG/PNG/ICO files into `EditorResources/Branding` beside its executable.

Replace the SVG source and rebuild to replace all uses together. The deliberately
bounded SVG subset supports a 128-square viewBox, an opaque rounded background
rectangle and up to eight simple filled shapes. Polygons retain their 32-vertex
limit. Paths support exactly one closed contour with explicit absolute `M`, `L`,
`C` and final `Z` commands, at most 64 commands/512 tokens, and coordinates inside
the viewBox. Cubic curves use bounded de Casteljau subdivision with a 1/64-unit
flatness tolerance (1/32 pixel at 256 pixels), at most twelve subdivisions and
512 flattened vertices per shape. Raster resources and the ImGui wordmark consume
the same validated contours; the wordmark buffer is sized from generated geometry.
Colors are opaque `#RRGGBB`; scripts, external images, transforms, strokes, holes,
relative paths, unsupported commands, self-intersections and degenerate contours
are rejected before writing outputs. The complete source remains bounded to 16 KiB.
No new SVG/raster dependency is required.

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
