# Runtime dependency notices

Exact revisions are enforced in `cmake/Dependencies.cmake`. Sources are fetched
from official upstream repositories into `.cache/upstream/` and excluded from Git.
Retain these notices with distributed binaries and packaged source dependencies.

The workspace LLVM-MinGW 20261202 compiler distribution is checksum-pinned in
`tools/Bootstrap.ps1`. MinGW game executables link its compiler runtimes statically
by default. Retained toolchain runtime notices are `licenses/LLVM.txt` (Apache-2.0
with LLVM exceptions) and `licenses/MinGW-w64-runtime.txt` (the upstream collection
of runtime notices). They are copied verbatim from that verified distribution.
These additional notices do not make editor libraries dependencies of a game.

| Dependency | Version / revision | License selected | Notice |
| --- | --- | --- | --- |
| Noto Sans CJK SC Regular (editor font only) | 2.004 / `523d033d6cb47f4a80c58a35753646f5c3608a78` | SIL Open Font License 1.1 | `licenses/NotoSansCJK.txt` |
| MoltenVK (bundled macOS runtime only) | 1.4.2 / `db66022459ffb663aa2b50f6b018bc2e124f5edf` | Apache-2.0 | `licenses/MoltenVK.txt` |
| MoltenVK SPIRV-Cross | `6c09849fe88c48eaed08413aa022aaa136a3a057` | Apache-2.0 | `licenses/Apache-2.0.txt` |
| MoltenVK cereal | `a56bad8bbb770ee266e930c95d37fff2a5be7fea` | BSD-3-Clause | `licenses/cereal.txt` |
| MoltenVK build inputs: SPIRV-Headers | `29981f65241605e08b0ede4cfeb999fe3b723c6a` | Upstream per-file notices, retained in full | `licenses/SPIRV-Headers.txt` |
| MoltenVK build inputs: SPIRV-Tools | `0d6fd73ca73830ccab5fa1f00ed5ed40124e2c55` | Apache-2.0 | `licenses/Apache-2.0.txt` |
| MoltenVK build inputs: Volk | `776893306c5d3b22b6185b5d4a258b81d94572bf` | MIT | `licenses/Volk.txt` |
| miniaudio | 0.11.26 / `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` | MIT No Attribution (dual-license choice) | `licenses/miniaudio.txt` |
| Lua | 5.5.1 / `7579fc9d7ed90240487251dfb69168f8e64e9294` | MIT | `licenses/Lua.txt` |
| Jolt Physics (CPU only) | 5.7.0 / `cf16769bb0ede9c45d57d06068ff0689e9702f5c` | MIT | `licenses/Jolt.txt` |
| Dear ImGui (editor only) | docking / `c1e71618a602b32b56e00cd2924775acd0f4f512` | MIT | `licenses/ImGui.txt` |
| Native File Dialog Extended (editor only) | 1.2.1 / `86d5f2005fe1c00747348a12070fec493ea2407e` | zlib | `licenses/NFDe.txt` |
| ImGuizmo (editor only) | `5b473bc30438dc128520b90b688745bca85c4a91` | MIT | `licenses/ImGuizmo.txt` |
| cpp-httplib (editor agent only) | 0.70.0 / `1f59c57662156cc07bd7638b68534d90b430dff1` | MIT | `licenses/cpp-httplib.txt` |
| GLFW | 3.4 / `7b6aead9fb88b3623e3b3725ebb42670cbe4c579` | zlib | `licenses/GLFW.txt` |
| GLM | 1.0.1 / `0af55ccecd98d4e5a8d1fad7de25ba429d60e863` | MIT (dual-license choice) | `licenses/GLM.txt` |
| nlohmann/json | 3.12.0 / `55f93686c01528224f448c19128836e7df245f72` | MIT | `licenses/nlohmann-json.txt` |
| cgltf | 1.15 / `360db1a95480fe102ae9c69b27c5d101167ff5ba` | MIT | `licenses/cgltf.txt` |
| MikkTSpace (Morten S. Mikkelsen) | `3e895b49d05ea07e4c2133156cfa94369e19e409` | zlib | `licenses/MikkTSpace.txt` |
| stb_image | `6b5799bae8a1fe3792691ef4b72ae26434c3e799` | MIT (dual-license choice) | `licenses/stb.txt` |
| glslang (development tool) | 16.7.0 / `d1af4663be4afac702c852479b233a93272165b9` | BSD/MIT/Apache notices, per source | `licenses/glslang.txt` |
| NVRHI | `648f745142a929a1a61c91799a3be1f6969bbcf8` | MIT | `licenses/NVRHI.txt` |
| Vulkan-Headers and bundled Vulkan-Hpp | 1.4.352 / `015e25c3c91b70eb1a754d36fb14c4ba6ad9b0b9` | Apache-2.0 or MIT, per-file SPDX | `licenses/Vulkan-Headers.md`, `licenses/Apache-2.0.txt`, `licenses/Khronos-MIT.txt` |

These licenses permit the bundled uses; preserve upstream copyright and license
notices, including the OFL conditions for the unmodified editor font. No
proprietary NVIDIA SDKs or DirectX backend are enabled.
The optional portable development tools are not runtime dependencies and are not
redistributed with the engine. Driver and validation-layer requirements remain
platform-specific and must be checked during packaging.

The editor font is the unmodified NotoSansCJKsc-Regular.otf from the Sans2.004
revision above, Copyright (c) 2014-2021 Adobe. Its upstream Git blob is
dc15562470b4f842321894787a0d066879ccff8b, size 16,437,364 bytes; the verified
SHA-256 is 2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b.
The OFL permits bundling with software while retaining the font's notice/license;
it prohibits selling the font by itself and limits reserved names for modified
versions. Aster does not modify the font. The source asset stays in .tools and
is copied with its notice into the editor's EditorResources directory. It is
excluded from the runtime SDK and game archives; the full SDK notice collection
may retain its editor-only notice. No system font installation is performed.

MoltenVK is Copyright (c) 2015-2026 The Brenwill Workshop Ltd.
The optional macOS bundle uses the official public-API MoltenVK-macos.tar release,
not the private-API variant. Its SHA-256 is
`f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e`;
the universal arm64/x86_64 dylib SHA-256 is
`aef00b13bcc808adf15b85bef9ae67393d92be7ed5dfe41cad16fa809e4a4c5f`.
Upstream dependency revisions come from that MoltenVK commit's ExternalRevisions.
These additional notices do not imply every build tool is linked into the dylib.
MoltenVK's Vulkan headers are revision
`e3b1eec08173d6b825cd3ac88c885a63b621504a`, under the existing Apache/MIT notices.
No MoltenVK binary or source cache is committed. See `docs/Export.md` for actual
bundling and platform validation status.
