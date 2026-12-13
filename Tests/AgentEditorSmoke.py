"""Exercise authenticated commands against a real Aster editor process."""
import argparse
import base64
from collections import deque
import json
import math
import os
from pathlib import Path
import plistlib
import queue
import re
import secrets
import shutil
import subprocess
import sys
import threading
import time
import uuid
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from EditorAgent import request_command
from ExportGame import verify_package


def is_graphics_diagnostic(line):
    return line.lstrip().startswith(("NVRHI:", "Vulkan:", "Vulkan shutdown:",
                                    "Interrupted graphics recording cleanup:"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    parser.add_argument("--debugger", type=Path, help="Run the editor under a workspace LLDB for crash diagnostics")
    args = parser.parse_args()
    root = args.scratch.resolve() / str(uuid.uuid4()) / "Editor-\u00e9-\u4e2d\u6587"
    root.mkdir(parents=True)
    entity_id = str(uuid.uuid4())
    scene = {"format": "aster.scene", "version": 1, "entities": [{
        "id": entity_id, "components": {"Tag": {"name": "Original"},
        "Transform": {"position": [0, 0, 0], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
        "MeshRenderer": {"asset": "Triangle.glb", "mesh": 0},
        "Environment": {"asset": "Studio.hdr", "intensity": 0.5, "rotation": 0}}}]}
    scene["entities"].append({"id": str(uuid.uuid4()), "components": {
        "Tag": {"name": "Preview camera"},
        "Transform": {"position": [0,0,4], "rotation": [1,0,0,0], "scale": [1,1,1]},
        "Camera": {"verticalFov": 1, "near": 0.1, "far": 100}}})
    (root / "Scene.json").write_text(json.dumps(scene), encoding="utf-8")
    prefab = {"format": "aster.scene", "version": 1, "entities": [{
        "id": str(uuid.uuid4()), "components": {"Tag": {"name": "Prefab copy"},
        "Transform": {"position": [1,2,3], "rotation": [1,0,0,0], "scale": [1,1,1]},
        "MeshRenderer": {"asset": "Triangle.glb", "mesh": 0}}}]}
    (root / "Prefab.json").write_text(json.dumps(prefab), encoding="utf-8")
    manifest = root / "Game.asterproject"
    manifest.write_text(json.dumps({"format": "aster.project", "version": 1,
                                   "name": "Agent smoke", "startScene": "Scene.json"}), encoding="utf-8")
    shutil.copyfile(Path(__file__).parent / "Fixtures" / "Triangle.glb", root / "Triangle.glb")
    shutil.copyfile(Path(__file__).parent / "Fixtures" / "Tone.wav", root / "Tone.wav")
    (root / "Behavior.lua").write_text("return {OnUpdate = function(self) local x,y,z = self:GetPosition(); self:SetPosition(x+1,y,z); self:SetName(Aster.Input.WasKeyPressed('Space') and 'Input step' or 'Playing') end}", encoding="utf-8")
    (root / "Studio.hdr").write_bytes(b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n" + bytes([128, 64, 32, 131]))
    token = secrets.token_hex(32)
    environment = os.environ.copy()
    environment["ASTER_AGENT_TOKEN"] = token
    environment["DESTDIR"] = str(root / "Forbidden-install-redirect")
    environment["CMAKE_INSTALL_MODE"] = "ABS_SYMLINK"
    command = [str(args.executable.resolve()), "--no-layout", "--agent-port", "0", "--project", str(manifest)]
    if args.require_validation:
        command.append("--require-validation")
    process = subprocess.Popen(command, env=environment, stdin=subprocess.DEVNULL,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8", errors="replace")
    endpoints = queue.Queue(maxsize=1)
    diagnostics = deque(maxlen=1000)
    graphics_diagnostics = deque(maxlen=16)
    diagnostics_lock = threading.Lock()
    debugger = None
    debug_readers = []
    debug_ready = threading.Event()
    failed = False

    def record(line):
        line = re.sub(r"Bearer [0-9a-fA-F]+", "Bearer <redacted>", line.replace(token, "<agent-token>"))
        with diagnostics_lock:
            diagnostics.append(line)
            if is_graphics_diagnostic(line):
                graphics_diagnostics.append(line)

    def read_debugger(stream):
        for line in stream:
            record(line)
            if line.strip() == "(lldb) continue":
                debug_ready.set()

    def read_output(stream):
        for line in stream:
            record(line)
            try:
                packet = json.loads(line)
                if isinstance(packet, dict) and packet.get("format") == "aster.agent.endpoint":
                    endpoints.put_nowait(packet["url"])
            except (ValueError, KeyError, queue.Full):
                pass

    readers = [threading.Thread(target=read_output, args=(stream,), daemon=True)
               for stream in (process.stdout, process.stderr)]
    for reader in readers:
        reader.start()
    try:
        startup_deadline = time.monotonic() + 20
        while True:
            try:
                url = endpoints.get(timeout=0.1)
                break
            except queue.Empty:
                if process.poll() is not None:
                    for reader in readers:
                        reader.join(timeout=2)
                    try:
                        url = endpoints.get_nowait()
                        break
                    except queue.Empty as error:
                        raise RuntimeError(f"Editor exited before publishing its endpoint: {process.returncode}") from error
                if time.monotonic() > startup_deadline:
                    raise RuntimeError("Editor did not publish its endpoint before the startup deadline")

        if args.debugger:
            # Attach only after driver/window initialization; native Popen remains
            # the owned process, so its real exit status and cleanup are preserved.
            debugger = subprocess.Popen(
                [str(args.debugger.resolve()), "--no-lldbinit", "--batch", "--attach-pid", str(process.pid),
                 "-o", "continue", "-k", "thread backtrace all", "-k", "process kill", "-k", "quit 1"],
                stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                text=True, encoding="utf-8", errors="replace")
            debug_readers = [threading.Thread(target=read_debugger, args=(stream,), daemon=True)
                             for stream in (debugger.stdout, debugger.stderr)]
            for reader in debug_readers:
                reader.start()
            debug_deadline = time.monotonic() + 30
            while not debug_ready.wait(0.1):
                if debugger.poll() is not None:
                    raise RuntimeError(f"Debugger attach exited with code {debugger.returncode}")
                if time.monotonic() > debug_deadline:
                    raise RuntimeError("Debugger did not resume the editor before its attach deadline")

        def call(method, parameters=None, expected_error=None):
            response = request_command(url, token, method, parameters)
            if expected_error:
                if response["ok"] or response["error"]["code"] != expected_error:
                    raise RuntimeError(f"Expected {expected_error}: {response}")
                return response
            if not response["ok"]:
                raise RuntimeError(f"Agent command failed: {response}")
            return response["result"]

        def revision():
            return call("editor.status")["revision"]

        original = call("scene.get")
        copied = call("prefab.instantiate", {"expectedRevision": revision(), "asset": "Prefab.json", "offset": [2,0,0]})
        copied_id = copied["entities"][0]
        copy_entity = next(entity for entity in call("scene.get")["scene"]["entities"] if entity["id"] == copied_id)
        if (copied_id == prefab["entities"][0]["id"] or copy_entity["components"]["Transform"]["position"] != [3,2,3]
                or call("editor.status")["selection"] != copied_id):
            raise RuntimeError("Prefab authoring did not preserve fields with fresh selection UUIDs")
        call("scene.undo", {"expectedRevision": revision()})
        if call("scene.get")["scene"] != original["scene"]:
            raise RuntimeError("Prefab authoring did not undo as one change")
        call("scene.redo", {"expectedRevision": revision()})
        if not any(entity["id"] == copied_id for entity in call("scene.get")["scene"]["entities"]):
            raise RuntimeError("Prefab redo did not preserve its created UUID")
        call("scene.undo", {"expectedRevision": revision()})
        original = call("scene.get")
        if call("viewport.status")["mode"] != "editor":
            raise RuntimeError("Editor did not start with its orbit camera")
        call("entity.duplicate", {"expectedRevision": revision(), "entity": entity_id}, "invalid_params")
        if call("scene.get") != original:
            raise RuntimeError("Rejected singleton duplication changed the document")
        duplicate_source = original["scene"]["entities"][1]
        duplicate = call("entity.duplicate", {"expectedRevision": revision(), "entity": duplicate_source["id"]})
        duplicate_scene = call("scene.get")["scene"]
        if (len(duplicate_scene["entities"]) != len(original["scene"]["entities"]) + 1
                or duplicate["entity"] == duplicate_source["id"]
                or duplicate_scene["entities"][-1]["id"] != duplicate["entity"]
                or duplicate_scene["entities"][-1]["components"] != duplicate_source["components"]
                or call("editor.status")["selection"] != duplicate["entity"]):
            raise RuntimeError("Live entity duplication did not preserve components or select its new UUID")
        call("scene.undo", {"expectedRevision": revision()})
        if call("scene.get")["scene"] != original["scene"]:
            raise RuntimeError("Entity duplication was not one undoable change")
        call("scene.redo", {"expectedRevision": revision()})
        if call("scene.get")["scene"] != duplicate_scene or call("editor.status")["selection"] != duplicate["entity"]:
            raise RuntimeError("Duplicate redo changed identity or selection")
        call("scene.undo", {"expectedRevision": revision()})
        original = call("scene.get")
        camera = call("viewport.camera", {"expectedRevision": revision(), "mode": "scene"})
        if camera["mode"] != "scene" or camera["active"] != "scene":
            raise RuntimeError("Authored camera preview was not selected")
        if call("viewport.navigate", {"expectedRevision": revision(), "orbit": [45, 20],
                                      "pan": [10, -5], "zoom": 1})["active"] != "scene":
            raise RuntimeError("Navigation changed the authored camera mode")
        captured = call("viewport.capture", {"maxEdge": 64})
        pixels = base64.b64decode(captured["data"], validate=True)
        if (captured["format"] != "aster.viewport.image" or captured["version"] != 1
                or captured["pixelFormat"] != "rgba8" or captured["origin"] != "top-left"
                or captured["encoding"] != "base64" or not 1 <= captured["width"] <= 64
                or not 1 <= captured["height"] <= 64
                or len(pixels) != captured["width"] * captured["height"] * 4
                or any(alpha != 255 for alpha in pixels[3::4])
                or len({pixels[index:index+4] for index in range(0, len(pixels), 4)}) < 3):
            raise RuntimeError("Viewport capture did not contain the rendered display image")
        png_path = root.parent / "Viewport-é-中文.png"
        capture_cli = subprocess.run(
            [sys.executable, str(Path(__file__).resolve().parents[1] / "tools" / "EditorAgent.py"),
             "--url", url, "--params", '{"maxEdge":32}', "--capture-output", str(png_path),
             "viewport.capture"], env=environment, capture_output=True, text=True,
            encoding="utf-8", errors="replace", timeout=15)
        if capture_cli.returncode or png_path.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
            raise RuntimeError("Viewport PNG CLI failed: " + capture_cli.stderr)
        cli_result = json.loads(capture_cli.stdout)
        if "data" in cli_result["result"] or cli_result["result"]["output"] != str(png_path):
            raise RuntimeError("Viewport PNG CLI did not summarize its created image")
        if call("scene.get")["scene"] != original["scene"] or revision() != original["revision"]:
            raise RuntimeError("Camera view changed authoring state")
        call("viewport.camera", {"expectedRevision": revision(), "mode": "editor"})
        for navigation in ({"orbit": [45, 20]}, {"pan": [35, -15]}, {"zoom": 1}):
            before_navigation = call("viewport.capture", {"maxEdge": 64})["data"]
            navigated = call("viewport.navigate", {"expectedRevision": revision(), **navigation})
            if navigated["active"] != "editor" or navigated["revision"] != revision():
                raise RuntimeError("Navigation changed camera mode or document revision")
            navigation_deadline = time.monotonic() + 3
            while call("viewport.capture", {"maxEdge": 64})["data"] == before_navigation:
                if time.monotonic() > navigation_deadline:
                    raise RuntimeError("Navigation did not change the rendered viewport")
                time.sleep(0.02)
        if call("scene.get") != original:
            raise RuntimeError("Viewport navigation changed the authoring scene")
        call("viewport.navigate", {"expectedRevision": str(uuid.uuid4()), "zoom": 1}, "stale_revision")
        call("viewport.navigate", {"expectedRevision": revision(), "zoom": 11}, "invalid_params")
        call("viewport.frame", {"expectedRevision": revision()})
        status = call("editor.status")
        if Path(status["project"]["root"]).resolve() != root or "editor.close" not in status["methods"]:
            raise RuntimeError("Incomplete editor project/capability status")
        initial_revision = original["revision"]
        assets = call("assets.list")
        if (assets["revision"] != initial_revision or assets["skipped"] != 0 or
                {entry["path"] for entry in assets["entries"]} !=
                {"Game.asterproject", "Scene.json", "Prefab.json", "Triangle.glb", "Studio.hdr", "Tone.wav", "Behavior.lua"} or
                call("scene.get") != original):
            raise RuntimeError("Asset browsing changed the document or omitted project files")
        export_recipe = {"format": "aster.export", "version": 1, "scenes": [],
                         "assets": ["Triangle.glb", "Studio.hdr", "Tone.wav", "Behavior.lua"]}
        export_preview = call("export.plan", {"recipe": export_recipe})
        if (export_preview["revision"] != initial_revision or
                set(export_preview["files"]) != {"Scene.json", *export_recipe["assets"]} or
                call("scene.get") != original):
            raise RuntimeError("Export preflight changed the document or omitted content")
        if original["scene"]["entities"][0]["id"] != entity_id:
            raise RuntimeError("Wrong editor scene")
        call("editor.select", {"expectedRevision": initial_revision, "entity": entity_id})
        commands = {"format": "aster.commands", "version": 1, "patch": [
            {"op": "test", "path": "/entities/0/id", "value": entity_id},
            {"op": "replace", "path": "/entities/0/components/Tag/name", "value": "Agent authored"},
            {"op": "replace", "path": "/entities/0/components/Transform/position", "value": [1, 0, 0]},
            {"op": "replace", "path": "/entities/0/components/Environment/intensity", "value": 2},
            {"op": "replace", "path": "/entities/0/components/Environment/rotation", "value": 0.5},
            {"op": "add", "path": "/entities/0/components/DirectionalLight", "value": {"color": [1, 0.5, 0.25], "intensity": 4}},
            {"op": "add", "path": "/entities/0/components/RigidBody", "value": {
                "motion": "static", "mass": 1, "friction": 0.5, "restitution": 0,
                "gravityScale": 1, "sensor": False, "continuous": True, "linearVelocity": [0, 0, 0]}},
            {"op": "add", "path": "/entities/0/components/Collider", "value": {"shape": "box", "halfExtents": [0.5, 0.5, 0.5]}},
            {"op": "add", "path": "/entities/0/components/Camera", "value": {"verticalFov": 1, "near": 0.25, "far": 250}},
            {"op": "add", "path": "/entities/0/components/Script", "value": {"asset": "Behavior.lua"}},
            {"op": "add", "path": "/entities/0/components/AudioSource", "value": {
                "asset": "Tone.wav", "volume": 0.5, "loop": True, "spatial": False, "autoPlay": False}},
            {"op": "add", "path": "/entities/0/components/RenderSettings", "value": {
                "exposure": 1, "shadows": False,
                "ambientOcclusion": {"enabled": False, "radius": 1, "bias": 0.05, "strength": 2}}}]}
        call("scene.apply", {"expectedRevision": initial_revision, "commands": commands})
        call("export.plan", {"recipe": export_recipe}, "unsaved_changes")
        call("scene.apply", {"expectedRevision": initial_revision, "commands": commands}, "stale_revision")
        call("editor.close", {"expectedRevision": revision()}, "unsaved_changes")
        call("scene.undo", {"expectedRevision": revision()})
        restored = call("scene.get")["scene"]["entities"][0]["components"]["Tag"]["name"]
        if restored != "Original":
            raise RuntimeError("Agent undo failed")
        if call("scene.get")["scene"]["entities"][0]["components"]["Environment"]["intensity"] != 0.5:
            raise RuntimeError("Agent environment undo failed")
        if "DirectionalLight" in call("scene.get")["scene"]["entities"][0]["components"]:
            raise RuntimeError("Agent light undo failed")
        if "RenderSettings" in call("scene.get")["scene"]["entities"][0]["components"]:
            raise RuntimeError("Agent render settings undo failed")
        undone = call("scene.get")["scene"]["entities"][0]["components"]
        if "RigidBody" in undone or "Collider" in undone:
            raise RuntimeError("Agent physics undo failed")
        if "Script" in undone:
            raise RuntimeError("Agent script undo failed")
        if "Camera" in undone:
            raise RuntimeError("Agent camera undo failed")
        if "AudioSource" in undone:
            raise RuntimeError("Agent audio undo failed")
        call("scene.redo", {"expectedRevision": revision()})
        before_invalid = revision()
        for invalid_patch in (
                [{"op": "remove", "path": "/entities/0/components/Transform"}],
                [{"op": "replace", "path": "/entities/0/components/Camera/near", "value": 300}]):
            call("scene.apply", {"expectedRevision": before_invalid, "commands": {
                "format": "aster.commands", "version": 1, "patch": invalid_patch}}, "invalid_params")
            if revision() != before_invalid:
                raise RuntimeError("Invalid component edit changed revision")
        call("viewport.frame", {"expectedRevision": revision()})
        call("assets.reload", {"expectedRevision": revision()})
        call("project.save", {"expectedRevision": revision()})
        saved = json.loads((root / "Scene.json").read_text(encoding="utf-8"))
        if saved["entities"][0]["components"]["Tag"]["name"] != "Agent authored":
            raise RuntimeError("Agent scene save failed")
        if saved["entities"][0]["components"]["Environment"] != {"asset": "Studio.hdr", "intensity": 2, "rotation": 0.5}:
            raise RuntimeError("Agent environment save failed")
        if saved["entities"][0]["components"]["DirectionalLight"] != {"color": [1, 0.5, 0.25], "intensity": 4}:
            raise RuntimeError("Agent light save failed")
        for patch in commands["patch"]:
            component = patch["path"].rsplit("/", 1)[-1]
            if component in ("RigidBody", "Collider", "Script", "AudioSource", "Camera") and saved["entities"][0]["components"][component] != patch["value"]:
                raise RuntimeError("Agent physics save failed")
        saved_settings = saved["entities"][0]["components"]["RenderSettings"]
        saved_bias = saved_settings["ambientOcclusion"]["bias"]
        if saved_settings != {
                "exposure": 1, "shadows": False,
                "ambientOcclusion": {"enabled": False, "radius": 1, "bias": saved_bias, "strength": 2}} or not math.isclose(saved_bias, 0.05, rel_tol=1e-6):
            raise RuntimeError("Agent render settings save failed")
        authored = call("scene.get")["scene"]
        authored_revision = revision()
        def control(action):
            return call("play." + action, {"expectedRevision": authored_revision,
                        "expectedPlayRevision": call("play.status")["playRevision"]})

        started = control("start")
        if started["state"] != "running":
            raise RuntimeError("Play did not start")
        if started["audioOutput"] != "offline":
            raise RuntimeError("Agent play opened audible output without opting in")
        call("play.start", {"expectedRevision": authored_revision,
             "expectedPlayRevision": started["playRevision"], "audible": "true"}, "invalid_params")
        if call("viewport.capture", {"maxEdge": 16})["format"] != "aster.viewport.image":
            raise RuntimeError("Viewport capture was unavailable during play")
        if call("viewport.camera", {"expectedRevision": authored_revision, "mode": "scene"})["mode"] != "scene":
            raise RuntimeError("Camera preview could not change during play")
        call("viewport.camera", {"expectedRevision": authored_revision, "mode": "editor"})
        call("scene.apply", {"expectedRevision": authored_revision, "commands": commands}, "busy")
        call("project.save", {"expectedRevision": authored_revision}, "busy")
        call("prefab.instantiate", {"expectedRevision": authored_revision, "asset": "Prefab.json"}, "busy")
        call("entity.duplicate", {"expectedRevision": authored_revision, "entity": entity_id}, "busy")
        call("export.plan", {"recipe": export_recipe}, "busy")
        call("editor.close", {"expectedRevision": authored_revision}, "busy")
        paused = control("pause")
        call("viewport.navigate", {"expectedRevision": authored_revision, "orbit": [-15, 5]})
        if call("play.status")["ticks"] != paused["ticks"]:
            raise RuntimeError("Viewport navigation advanced paused gameplay")
        input_step = call("play.input_step", {"expectedRevision": authored_revision,
                          "expectedPlayRevision": paused["playRevision"],
                          "input": {"keys": [{"name": "Space", "down": True},
                                              {"name": "Space", "down": False}]}})
        if (input_step["ticks"] != paused["ticks"] + 1
                or call("play.get")["scene"]["entities"][0]["components"]["Tag"]["name"] != "Input step"):
            raise RuntimeError("Explicit input step did not reach gameplay Lua")
        call("play.input_step", {"expectedRevision": authored_revision,
             "expectedPlayRevision": paused["playRevision"], "input": {}}, "stale_play_revision")
        paused = call("play.status")
        stepped = control("step")
        if stepped["state"] != "paused" or stepped["ticks"] != paused["ticks"] + 1:
            raise RuntimeError("Paused single step failed")
        call("play.step", {"expectedRevision": authored_revision,
             "expectedPlayRevision": paused["playRevision"]}, "stale_play_revision")
        if call("play.status")["ticks"] != stepped["ticks"]:
            raise RuntimeError("Stale single step advanced simulation")
        preview = call("play.get")["scene"]["entities"][0]["components"]
        if preview["Tag"]["name"] != "Playing" or preview["Transform"]["position"][0] <= 0:
            raise RuntimeError("Play scene did not run Lua")
        if call("scene.get")["scene"] != authored or revision() != authored_revision:
            raise RuntimeError("Play mutated authoring data")
        if control("resume")["state"] != "running":
            raise RuntimeError("Play did not resume")
        if control("stop")["state"] != "stopped":
            raise RuntimeError("Play did not stop")
        if call("play.status")["audioOutput"] != "none":
            raise RuntimeError("Stopped play retained its audio mode")
        if call("play.get")["scene"] is not None or call("scene.get")["scene"] != authored:
            raise RuntimeError("Stopping play failed to restore authoring view")
        created_root = root / "Created-\u00e9"
        created = call("project.create", {"expectedRevision": revision(), "path": str(created_root),
                       "name": "Agent project \u00e9"})
        if created["project"]["name"] != "Agent project \u00e9" or created["modified"]:
            raise RuntimeError("Live project creation failed")
        created_scene = call("scene.get")["scene"]["entities"]
        if len(created_scene) != 1 or "Camera" not in created_scene[0]["components"]:
            raise RuntimeError("Created project has no validated starter camera")
        if not (created_root / "Game.asterproject").is_file() or not (created_root / "Game.asterexport").is_file():
            raise RuntimeError("Created project files are missing")
        export_revision = revision()
        export_scene = call("scene.get")["scene"]
        exported = root / "Live-editor-\u4e2d\u6587.zip"
        for field, value in (("bundleIdentifier", "bad/identifier"), ("bundleVersion", "0.0.0"),
                             ("bundleIdentifier", True), ("bundleVersion", None)):
            call("export.start", {"expectedRevision": export_revision, "recipePath": "Game.asterexport",
                                  "outputPath": str(exported), field: value}, "invalid_params")
        export_options = {"bundleIdentifier": "com.example.AsterAgent", "bundleVersion": "42.7.9"} if sys.platform == "darwin" else {}
        job = call("export.start", {"expectedRevision": export_revision,
                   "recipePath": "Game.asterexport", "outputPath": str(exported), **export_options})
        export_deadline = time.monotonic() + 40
        while job["state"] == "running":
            if time.monotonic() > export_deadline:
                call("export.cancel", {"expectedRevision": export_revision, "expectedJobID": job["jobID"]})
                raise RuntimeError("Live export did not finish")
            time.sleep(0.05)
            job = call("export.status")
        if job["state"] != "succeeded" or not exported.is_file():
            raise RuntimeError(f"Live export failed: {job}")
        verify_package(exported)
        if sys.platform == "darwin":
            with zipfile.ZipFile(exported) as archive:
                plist = plistlib.loads(archive.read("AsterGame.app/Contents/Info.plist"))
                if plist["CFBundleIdentifier"] != export_options["bundleIdentifier"] or plist["CFBundleVersion"] != export_options["bundleVersion"]:
                    raise RuntimeError("Live export lost custom bundle metadata")
        if (call("scene.get")["scene"] != export_scene or revision() != export_revision or
                list(root.glob(".aster-editor-export-*")) or (root / "Forbidden-install-redirect").exists()):
            raise RuntimeError("Export changed authoring state or left temporary files")
        if debugger is not None and debugger.poll() is not None:
            raise RuntimeError(f"Debugger exited before editor shutdown: {debugger.returncode}")
        call("editor.close", {"expectedRevision": revision()})
        exit_code = process.wait(timeout=10)
        if exit_code != 0:
            raise RuntimeError(f"Editor exited with code {exit_code} (0x{exit_code & 0xffffffff:08x})")
        if debugger is not None and debugger.wait(timeout=10) != 0:
            raise RuntimeError(f"Debugger exited with code {debugger.returncode}")
        for reader in readers:
            reader.join(timeout=2)
        if any(reader.is_alive() for reader in readers):
            raise RuntimeError("Editor output remained open after native exit")
        with diagnostics_lock:
            late_diagnostics = list(graphics_diagnostics)
        if late_diagnostics:
            raise RuntimeError("Editor graphics/shutdown diagnostics: " + "".join(late_diagnostics))
        print(f"Live editor agent inspect/edit/conflict/undo/redo/save/close passed; scratch: {str(root)!a}")
    except Exception:
        failed = True
        raise
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=5)
        if debugger is not None:
            try:
                debugger.wait(timeout=5)
            except subprocess.TimeoutExpired:
                debugger.terminate()
                try:
                    debugger.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    debugger.kill()
                    debugger.wait(timeout=5)
            for reader in debug_readers:
                reader.join(timeout=2)
            for reader, stream in zip(debug_readers, (debugger.stdout, debugger.stderr)):
                if not reader.is_alive():
                    stream.close()
        for reader in readers:
            reader.join(timeout=2)
        # A debugger/child can retain an inherited pipe after the direct process
        # exits. Never deadlock closing a TextIOWrapper while its reader owns it.
        for reader, stream in zip(readers, (process.stdout, process.stderr)):
            if not reader.is_alive():
                stream.close()
        if failed:
            with diagnostics_lock:
                messages = list(diagnostics)
            print("".join(messages), file=sys.stderr)


if __name__ == "__main__":
    main()
