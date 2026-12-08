# Static model and image assets

`GltfImporter::Import(path)` loads core glTF 2.0 `.gltf` and `.glb` assets into
owned CPU data, without a graphics device. Imported data includes indexed or
unindexed triangle meshes, positions, normals, optional tangents/color, UV sets
0 and 1, material references, metallic/roughness PBR factors, texture bindings and
samplers, decoded RGBA texture pixels, node hierarchy and local/world matrices.
The selected glTF scene's roots are retained; absent a default scene, parentless
nodes are exposed as roots. Positions remain in glTF's right-handed meter units.

Missing normals produce flat faces with split vertices and discard authored
tangents as required by glTF. Normal-mapped primitives without tangents generate
MikkTSpace bases from their normal texture's raw UV set; missing UV sets fail.
Tangent seams split vertices within the existing import budget. The standalone
`GenerateTangents` API returns an isolated mesh, preserves other attributes, and
uses normalized normals internally without modifying source normals. Uniform
coordinate scaling bounds intermediate float arithmetic. Degenerate UVs use a
deterministic orthogonal fallback. Authored tangents are preserved when normals
exist. Texture transforms affect sampling rather than these authored/generated
bases. Normal-map GPU sampling is still pending.
Texture transforms and unlit materials are preserved. Optional
extensions without an implemented representation fall back to core glTF semantics.
Unknown required extensions, compressed/sparse accessors, non-triangle topology,
skin/animation/morph data and GPU-instancing extensions are rejected explicitly.
Additional format coverage will be introduced with tests rather than silently
discarding required behavior.

Buffers and images may be embedded in the document/GLB or stored in files beneath
the source asset's directory. External resource paths are resolved canonically
and must remain beneath that directory; remote fetches are not performed. Import
constructs a new owned model and publishes no partial asset when an error occurs.
The asset tree should be stable while importing; path checks do not establish an
OS sandbox against concurrent filesystem changes.

Limits: 64 MiB per source/resource file, 256 MiB cumulative external reads/parser
allocations/image output each, 1,000,000 output vertices, 3,000,000 indices, and
hierarchy depth 256. Checked accessor arithmetic precedes buffer access. Cgltf's
allocator is budgeted, and all parsing/buffer-loading resources use RAII cleanup.

`ImageDecoder` supports PNG/JPEG to 8-bit RGBA and Radiance HDR to float RGBA.
It preserves top-left pixel order and changes no global flip/gamma state. Encoded
images are limited to 64 MiB, dimensions to 16384, and decoded pixels to 16,777,216.
Decode rejects a mismatched LDR/HDR API and non-finite HDR pixels. The core glTF
texture importer uses the LDR decoder; HDR decoding is for environment-map work.

`BuildImageMipChain` builds an area-filtered pyramid through 1x1, handling odd
dimensions without dropping edge pixels. sRGB color is filtered in linear light;
alpha and data textures use linear values. GPU base-color uploads include all
levels, with a 256 MiB total texture/mip budget. Non-mip glTF filters restrict the
bound view to level zero; mip filters select the full chain.

`MeshRendererComponent` stores a portable project-relative asset path and uint32
mesh index. Its codec, path validation and agent inspection are implemented.
GPU indexed-mesh upload and depth-tested material previews are implemented. The
pass samples sRGB base-color textures with UV transforms, applies metallic and
roughness factors through GGX/Smith/Schlick direct lighting, and supports opaque,
alpha-masked, unlit, double-sided and mirrored instances. It tone maps lit color
and converts output to sRGB. Blended transparency is explicitly rejected until the
HDR scene pipeline can composite it correctly. Normal/metallic-roughness/emissive/
occlusion texture sampling, IBL and the project asset cache remain under development.
Validating a scene reference checks syntax, not file existence or mesh-index availability;
those checks belong to project asset resolution.

Fixtures in `Tests/Fixtures` are Aster-authored, including embedded and external
glTF and GLB variants. Regenerate them with `py tools/GenerateAssetFixtures.py`;
Python is not required to run the asset tests. Tests cover geometry,
material/texture data, flat normals, scene transforms, image pixels, HDR intervals,
malformed accessors/indices, invalid materials, cyclic nodes, unsupported features,
missing files and path escape to a real sibling resource.
