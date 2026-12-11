# Static model and image assets

`GltfImporter::Import(path)` loads core glTF 2.0 `.gltf` and `.glb` assets into
owned CPU data, without a graphics device. Imported data includes indexed or
unindexed triangle meshes, positions, normals, optional tangents/color, UV sets
0 and 1, material references, metallic/roughness PBR factors, texture bindings and
samplers, decoded RGBA texture pixels, node hierarchy and local/world matrices.
The selected glTF scene's roots are retained; absent a default scene, parentless
nodes are exposed as roots. Positions remain in glTF's right-handed meter units.

Missing normals produce flat faces with split vertices and discard authored
tangents as required by glTF. Lit normal-mapped primitives without tangents generate
MikkTSpace bases from their normal texture's raw UV set; missing UV sets fail.
Tangent seams split vertices within the existing import budget. The standalone
`GenerateTangents` API returns an isolated mesh, preserves other attributes, and
uses normalized normals internally without modifying source normals. Uniform
coordinate scaling bounds intermediate float arithmetic. Degenerate UVs use a
deterministic orthogonal fallback. Authored tangents are preserved when normals
exist. Texture transforms affect sampling rather than these authored/generated
bases. Unlit materials ignore normal maps and need no generated basis.
Texture transforms and unlit materials are preserved. Optional
extensions without an implemented representation fall back to core glTF semantics.
Unknown required extensions, compressed/sparse accessors, non-triangle topology,
skin/animation/morph data and GPU-instancing extensions are rejected explicitly.
Additional format coverage will be introduced with tests rather than silently
discarding required behavior.

Buffers and images may be embedded in the document/GLB or stored in files beneath
the source asset's directory. External resource paths are resolved canonically
and must remain beneath that directory; remote fetches are not performed. External
URI percent escapes must be complete hexadecimal pairs and must not decode to
NUL. Checks run before buffer/image loading so a NUL cannot silently truncate a
filename. Valid encoded spaces, UTF-8 and literal percent signs are preserved. Import
constructs a new owned model and publishes no partial asset when an error occurs.
The asset tree should be stable while importing; path checks do not establish an
OS sandbox against concurrent filesystem changes.

Before cgltf parsing, the existing JSON library streams a UTF-8 canonical source
without constructing another JSON DOM. This resolves JSON-escaped property names,
Unicode/surrogate pairs and escaped URI slashes. The adapter then decodes the
remaining ASCII escapes in imported names and resource strings. Literal text such
as \u0000 remains literal when correctly JSON-escaped; actual NUL string values
or keys are rejected because cgltf's string interface cannot represent them.
Malformed UTF-8, isolated surrogates and JSON nesting beyond 256 are rejected.
Source and canonical output retain the 64 MiB limit. Canonicalization uses separate
bounded source/output buffers and transient parser string scratch; it does not
change files. Its normalized input remains charged to cgltf's allocation budget
and outlives all parsed views. GLB headers/JSON lengths are checked and updated in
memory while binary chunks remain byte-for-byte unchanged.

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
alpha and data textures use linear values. GPU uploads include all
levels, with a 256 MiB total texture/mip budget. Image uploads are shared by image
and color space, so color and data uses of one image receive separate formats.
Only referenced images are uploaded. Non-mip glTF filters restrict the
bound view to level zero; mip filters select the full chain.

Portable asset references use valid UTF-8 text with a 4096-byte limit. Core
validation rejects overlong sequences, surrogate scalars, out-of-range code
points and malformed/truncated continuation bytes, as well as unsafe path
segments, reserved device names and ASCII control bytes. Validation performs no
filesystem I/O or normalization. Native path conversion and actual filesystem
availability are separate operations.

`MeshRendererComponent` stores a portable project-relative asset path and uint32
mesh index. Its codec, path validation and agent inspection are implemented.
GPU indexed-mesh upload and depth-tested material previews are implemented. The
pass samples sRGB base-color and emissive maps, linear metallic/roughness,
normal and occlusion maps, each with its own UV set/transform and sampler.
Metallic uses the blue channel, roughness green, occlusion red. Normal maps use
tangent-space +Y, normal scale, and transform handedness; double-sided back faces
reverse the basis. CPU-authored normal-mapped meshes must provide tangents (use
`GenerateTangents`); glTF import generates them when necessary.
The pass applies GGX/Smith/Schlick direct lighting and supports opaque,
alpha-masked, alpha-blended, unlit, double-sided and mirrored instances. Mesh
output is linear RGBA16F, bounded to its finite range [0,65504]; a separate `ToneMapper` pass applies
exposure, the fitted filmic curve and sRGB conversion to a distinct UNORM display
target. The API accepts exposure in stops [-16,16]; the viewport/runtime currently
use zero stops. The display pass follows all scene meshes and precedes editor UI.
Unlit materials use base color only and receive the same display transform.
Blended primitives render after opaque/masked geometry, back-to-front by their
bounds-center clip depth across all scene models. Standard source-over blending
uses vertex, base-color-factor and texture alpha, without depth writes; opaque
depth still rejects hidden fragments. Opaque alpha is ignored and mask survivors
remain fully opaque, following [glTF alpha coverage](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#alpha-coverage).
Equal-depth blended centers retain scene order. Intersecting/self-overlapping
transparent triangles are not split or order-independent; their composition may
be imperfect. Blended surfaces do not cast shadows or contribute SSAO depth.
Occlusion affects the simple ambient term only; emission is added in HDR.
IBL, shadows and SSAO are described in their dedicated documents. GPU readback tests
cover material channels, shared color/data images, normal directions and mirrored
bases, zero normal scale, ambient-only occlusion, emission and per-map UV transforms.
They also measure radiance 4.0 in the HDR target before display conversion and
check asymmetric HDR quadrants, exposure changes, saturation and negative input.
Validating a scene reference checks syntax, not file existence or mesh-index availability;
those checks belong to project asset resolution.

Fixtures in `Tests/Fixtures` are Aster-authored, including embedded and external
glTF and GLB variants. Regenerate them with `py tools/GenerateAssetFixtures.py`;
Python is not required to run the asset tests. Tests cover geometry,
material/texture data, flat normals, scene transforms, image pixels, HDR intervals,
malformed accessors/indices, invalid materials, cyclic nodes, unsupported features,
missing files and path escape to a real sibling resource.
