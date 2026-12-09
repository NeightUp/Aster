# Gameplay input

`InputState` is a display-independent, single-threaded event accumulator in the
core library. Window's GLFW adapter supplies keyboard, eight mouse buttons,
cursor position, scroll and focus events. The editor's ImGui adapter chains these
callbacks. The native window user pointer and input callbacks are reserved;
other integrations must preserve/chain them.

Down state persists until release. Pressed/released flags record transitions,
including a complete tap between ticks. Repeated key-down events do not create
new presses. Multiple transitions of one kind within a tick coalesce into one
boolean flag. EndTick clears edges and scroll after every simulation tick;
it preserves held controls and absolute cursor position. Events survive rendered
frames with no tick, and only the first catch-up tick consumes an edge. All Lua
instances in that tick see the same state before runtime consumes it.

Focus loss releases held keys/buttons, clears pending presses/scroll and prevents
new presses while unfocused. Release flags remain available until EndTick.
Cursor coordinates are logical window-content pixels, with origin at top left;
they are not framebuffer pixels on high-DPI displays. Cursor values must be
finite within +/-1e9. Scroll accumulates finite offsets, clamped to +/-10000 per
axis per tick. Invalid public enum values/names/numbers are rejected in Release.
The GLFW callbacks filter unsupported keys and invalid numeric events before
calling the core; no exception is expected to cross the native callback boundary.

ScriptWorld's optional sixth argument supplies a const InputState pointer that
must outlive it. Runtime injects its window state. Hosts must feed events and call
EndTick after all scripts/systems have consumed the tick. Missing input reports a
Lua error instead of silently claiming controls are released.

Lua exposes these functions under `Aster.Input`:

- IsKeyDown(name), WasKeyPressed(name), WasKeyReleased(name)
- IsMouseDown(name), WasMousePressed(name), WasMouseReleased(name)
- GetCursorPosition() and GetScroll(), returning x,y
- IsFocused()

Names are case-sensitive. Keys include A–Z, 0–9, Space, Enter, Escape, Tab,
Backspace, Delete, Left/Right/Up/Down, Home/End, PageUp/PageDown, Left/Right versions
of Shift/Control/Alt/Super, and F1–F12. Mouse names are Left, Right, Middle,
Button4 through Button8. These are key symbols rather than text input;
text/IME, gamepads, rebinding and relative/captured mouse input remain pending.

`AsterRuntime --scene Examples/Input.aster.json` runs a sphere controlled by Lua.
Arrow presses move it, Space raises it, left click resets it, and scroll changes
its height. The example and generated project use the existing gallery assets.
Headless tests cover transitions, focus, numeric bounds, name round trips and
multiple scripts sharing edges across catch-up ticks. A window adapter test
invokes installed callbacks without synthesizing OS events. Actual interactive
checks are recorded separately in `docs/Validation.md`.
