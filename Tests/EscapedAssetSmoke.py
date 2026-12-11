"""Export and launch an owned game with JSON-escaped glTF keys and UTF-8 resources."""
import argparse
import json
from pathlib import Path
import shutil
import uuid
from ExportGameSmoke import main as export_smoke, run


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cmake", "build", "scene_tool", "scratch"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--require-validation", action="store_true")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--loader-only", action="store_true")
    mode.add_argument("--package-only", action="store_true")
    args = parser.parse_args()
    if (args.loader_only or args.package_only) and args.require_validation:
        parser.error("Loader/package-only checks do not perform GPU validation")
    root = args.scratch.resolve() / str(uuid.uuid4())
    root.mkdir(parents=True)
    source = root / "project"
    tool = str(args.scene_tool.resolve())
    run([tool, "create-project", str(source), "Escaped asset game \u4e2d\u6587 \U0001f680"], timeout=15)
    fixtures = Path(__file__).resolve().parent / "Fixtures"
    (source / "Assets" / "Sub").mkdir(parents=True)
    (source / "Scripts").mkdir()
    model_name = "Assets/Model-\u4e2d\u6587-\U0001f680.gltf"
    buffer_name = "Triangle-\u4e2d\u6587-\U0001f680.bin"
    image_name = "Sub/White-\u4e2d\u6587-\U0001f680.png"
    shutil.copyfile(fixtures / "Triangle.bin", source / "Assets" / buffer_name)
    shutil.copyfile(fixtures / "White.png", source / "Assets" / image_name)
    model = json.loads((fixtures / "External.gltf").read_text(encoding="utf-8"))
    label = 'Quoted "asset" \\ literal \\u0000 \u4e2d\u6587 \U0001f680'
    model["buffers"][0]["uri"] = buffer_name
    model["images"][0]["uri"] = image_name
    for field in ("images", "materials", "meshes", "nodes"):
        model[field][0]["name"] = label
    model["extensionsRequired"] = ["KHR_materials_unlit"]
    model["extensionsUsed"] = ["KHR_materials_unlit"]
    model["materials"][0].setdefault("extensions", {})["KHR_materials_unlit"] = {}
    encoded = json.dumps(model, ensure_ascii=True)
    for before, after in (("\"asset\"", "\"a\\u0073set\""),
                          ("\"buffers\"", "\"bu\\u0066fers\""),
                          ("Sub/", "Sub\\/"),
                          ("KHR_materials_unlit", "KHR_materials_\\u0075nlit")):
        if before not in encoded:
            raise RuntimeError("Escaped glTF fixture is missing its intended field")
        encoded = encoded.replace(before, after)
    if json.loads(encoded) != model:
        raise RuntimeError("JSON escape fixture changed model semantics")
    (source / model_name).write_text(encoded, encoding="utf-8")
    script = "local expected = " + json.dumps(model_name, ensure_ascii=False) + "\n" + """return {
    OnCreate = function(self)
        local asset, mesh = self:GetMeshRenderer()
        assert(asset == expected and mesh == 0)
    end,
    OnUpdate = function(self, dt)
        assert(dt > 0)
        local asset, mesh = self:GetMeshRenderer()
        assert(asset == expected and mesh == 0)
    end
}
"""
    (source / "Scripts" / "Probe.lua").write_text(script, encoding="utf-8")
    entity = {"id": str(uuid.uuid4()), "components": {
        "Tag": {"name": "Escaped triangle \u4e2d\u6587"},
        "Transform": {"position": [-0.5, -0.5, 0], "rotation": [1, 0, 0, 0], "scale": [1, 1, 1]},
        "MeshRenderer": {"asset": model_name, "mesh": 0}, "Script": {"asset": "Scripts/Probe.lua"}}}
    commands = source / "Commands.json"
    commands.write_text(json.dumps({"format": "aster.commands", "version": 1,
                                   "patch": [{"op": "add", "path": "/entities/-", "value": entity}]}), encoding="utf-8")
    scene = source / "Main.aster.json"
    applied = run([tool, "apply", str(scene), str(commands)], timeout=15)
    scene.write_text(applied.stdout, encoding="utf-8")
    recipe = source / "Game.asterexport"
    recipe.write_text(json.dumps({"format": "aster.export", "version": 1, "scenes": [],
                                  "assets": [model_name, "Assets/" + buffer_name,
                                             "Assets/" + image_name, "Scripts/Probe.lua"]}), encoding="utf-8")
    originals = {path: path.read_bytes() for path in source.rglob("*") if path.is_file()}
    arguments = [str(args.cmake.resolve()), str(args.build.resolve()), tool,
                 str(source / "Game.asterproject"), str(recipe), str(root / "exports"), "--config", args.config]
    if args.loader_only:
        arguments.append("--loader-only")
    if args.package_only:
        arguments.append("--package-only")
    if args.require_validation:
        arguments.append("--require-validation")
    export_smoke(arguments)
    if any(path.read_bytes() != data for path, data in originals.items()):
        raise RuntimeError("Exported escaped-asset validation changed source files")
    print("Escaped glTF package and source preservation validated;",
          "packaging only (runtime not launched)" if args.package_only else
          "loader only (gameplay not executed)" if args.loader_only else "GPU startup and Lua assertions passed")


if __name__ == "__main__":
    main()
