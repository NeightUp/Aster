"""Exercise authenticated commands against a real Aster editor process."""
import argparse
from collections import deque
import json
import math
import os
from pathlib import Path
import queue
import secrets
import shutil
import subprocess
import sys
import threading
import time
import uuid

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from EditorAgent import request_command
from ExportGame import verify_package


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("scratch", type=Path)
    parser.add_argument("--require-validation", action="store_true")
    args = parser.parse_args()
    root = args.scratch.resolve() / str(uuid.uuid4()) / "Editor-\u00e9-\u4e2d\u6587"
    root.mkdir(parents=True)
    entity_id = str(uuid.uuid4())
    scene = {"format": "aster.scene", "version": 1, "entities": [{
        "id": entity_id, "components": {"Tag": {"name": "Original"},
        "Transform": {"position": [0, 0, 0], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
        "MeshRenderer": {"asset": "Triangle.glb", "mesh": 0},
        "Environment": {"asset": "Studio.hdr", "intensity": 0.5, "rotation": 0}}}]}
    (root / "Scene.json").write_text(json.dumps(scene), encoding="utf-8")
    manifest = root / "Game.asterproject"
    manifest.write_text(json.dumps({"format": "aster.project", "version": 1,
                                   "name": "Agent smoke", "startScene": "Scene.json"}), encoding="utf-8")
    shutil.copyfile(Path(__file__).parent / "Fixtures" / "Triangle.glb", root / "Triangle.glb")
    shutil.copyfile(Path(__file__).parent / "Fixtures" / "Tone.wav", root / "Tone.wav")
    (root / "Behavior.lua").write_text("return {OnUpdate = function(self) local x,y,z = self:GetPosition(); self:SetPosition(x+1,y,z); self:SetName('Playing') end}", encoding="utf-8")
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
    diagnostics = deque(maxlen=200)

    def read_errors():
        for line in process.stderr:
            diagnostics.append(line)
            try:
                packet = json.loads(line)
                if isinstance(packet, dict) and packet.get("format") == "aster.agent.endpoint":
                    endpoints.put_nowait(packet["url"])
            except (ValueError, KeyError, queue.Full):
                pass

    reader = threading.Thread(target=read_errors, daemon=True)
    reader.start()
    try:
        url = endpoints.get(timeout=20)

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
        status = call("editor.status")
        if Path(status["project"]["root"]).resolve() != root or "editor.close" not in status["methods"]:
            raise RuntimeError("Incomplete editor project/capability status")
        initial_revision = original["revision"]
        assets = call("assets.list")
        if (assets["revision"] != initial_revision or assets["skipped"] != 0 or
                {entry["path"] for entry in assets["entries"]} !=
                {"Game.asterproject", "Scene.json", "Triangle.glb", "Studio.hdr", "Tone.wav", "Behavior.lua"} or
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
        call("scene.apply", {"expectedRevision": authored_revision, "commands": commands}, "busy")
        call("project.save", {"expectedRevision": authored_revision}, "busy")
        call("export.plan", {"recipe": export_recipe}, "busy")
        call("editor.close", {"expectedRevision": authored_revision}, "busy")
        paused = control("pause")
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
        job = call("export.start", {"expectedRevision": export_revision,
                   "recipePath": "Game.asterexport", "outputPath": str(exported)})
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
        if (call("scene.get")["scene"] != export_scene or revision() != export_revision or
                list(root.glob(".aster-editor-export-*")) or (root / "Forbidden-install-redirect").exists()):
            raise RuntimeError("Export changed authoring state or left temporary files")
        call("editor.close", {"expectedRevision": revision()})
        if process.wait(timeout=10) != 0:
            raise RuntimeError("Editor exited with an error")
        reader.join(timeout=2)
        print(f"Live editor agent inspect/edit/conflict/undo/redo/save/close passed; scratch: {str(root)!a}")
    except Exception:
        print("".join(diagnostics), file=sys.stderr)
        raise
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=5)
        process.stdout.close()
        reader.join(timeout=2)
        process.stderr.close()


if __name__ == "__main__":
    main()
