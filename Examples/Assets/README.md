# Example asset provenance

`Triangle.glb`, `Studio.hdr` and `MaterialGallery.glb` are Aster-authored fixtures.
Regenerate them with `tools/GenerateAssetFixtures.py` and
`tools/GenerateMaterialGallery.py`. The studio fixture is a constant HDR color;
the gallery contains spheres and a floor with known PBR parameters.
`tools/GeneratePhysicsExample.py` creates the falling-spheres scene/project using
these same meshes and HDRI; it adds no third-party assets.
The generator also writes ScriptedPhysics, whose three spheres reference the
Aster-authored `Examples/Scripts/Bounce.lua` lifecycle example.
PrefabPhysics uses the Aster-authored SpawnSpheres.lua script and generated
Prefabs/Sphere.aster.json to create three independently scripted bodies.
`Tone.wav` is an Aster-authored 440 Hz PCM fixture generated with
`tools/GenerateAudioFixtures.py`; Audio.aster.json uses it for scripted playback.
EngineValidation uses the same authored fixtures and retained HDRI provenance.
Its Aster-owned Transparency.gltf contains two overlapping unlit alpha-blended
cards, regenerated with tools/GenerateTransparency.py, and is included in exports.
Its gameplay script and `tools/GenerateEngineValidation.py` are Aster-authored.

BlockFall.gltf, its cube palette, grid, panels and hand-authored geometric 3x5
lettering are Aster-owned. Regenerate its geometry and scene/project/export files
with tools/GenerateBlockFall.py. The game also uses the Aster-owned Tone.wav;
its export has no HDRI, font file or other external asset dependency.

`StudioSmall09_1k.hdr` is **Studio Small 09** by **Sergej Majboroda**, from
[Poly Haven](https://polyhaven.com/a/studio_small_09), provided under
[CC0 1.0 Universal](https://polyhaven.com/license). The downloaded HDR is
unchanged. It is included so the material gallery works without runtime network
access. `tools/FetchExampleAssets.ps1` can restore the exact pinned file.

- Source: https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/studio_small_09_1k.hdr
- Size: 1,615,248 bytes
- SHA-256: `e7cfda5f4e98e623db12b8bfd0184e048488e4855d9c83e2751fb44a32e80c45`
- Official metadata MD5: `d5d7eb9d26d341d6aa4d11c1a54fd97c`
- Retrieved: 2026-12-08

Retain this provenance with copied example projects. The third-party engine
dependency notices are maintained separately in `third_party/`.
