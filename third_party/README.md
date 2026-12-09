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
| miniaudio | 0.11.26 / `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` | MIT No Attribution (dual-license choice) | `licenses/miniaudio.txt` |
| Lua | 5.5.1 / `7579fc9d7ed90240487251dfb69168f8e64e9294` | MIT | `licenses/Lua.txt` |
| Jolt Physics (CPU only) | 5.7.0 / `cf16769bb0ede9c45d57d06068ff0689e9702f5c` | MIT | `licenses/Jolt.txt` |
| Dear ImGui (editor only) | docking / `c1e71618a602b32b56e00cd2924775acd0f4f512` | MIT | `licenses/ImGui.txt` |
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

These permissive dependencies permit redistribution; preserve upstream copyright
and license notices. No proprietary NVIDIA SDKs or DirectX backend are enabled.
The optional portable development tools are not runtime dependencies and are not
redistributed with the engine. Driver, validation-layer, and MoltenVK deployment
requirements remain platform-specific and must be checked during packaging.
