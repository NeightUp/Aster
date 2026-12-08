include(FetchContent)

# A source cache shared by build configurations, with immutable Git identities.
function(aster_dependency name repository revision)
    set(source_dir "${PROJECT_SOURCE_DIR}/.cache/upstream/${name}")
    if(EXISTS "${source_dir}/.git")
        execute_process(COMMAND git -C "${source_dir}" rev-parse HEAD
            OUTPUT_VARIABLE actual_revision OUTPUT_STRIP_TRAILING_WHITESPACE
            COMMAND_ERROR_IS_FATAL ANY)
        if(NOT actual_revision STREQUAL revision)
            message(FATAL_ERROR "${name}: cached revision ${actual_revision} does not match ${revision}")
        endif()
        string(TOUPPER "${name}" upper_name)
        set(FETCHCONTENT_SOURCE_DIR_${upper_name} "${source_dir}")
    endif()
    FetchContent_Declare(${name}
        GIT_REPOSITORY "${repository}"
        GIT_TAG "${revision}"
        GIT_SUBMODULES ""
        UPDATE_DISCONNECTED TRUE
        SOURCE_DIR "${source_dir}"
        SYSTEM
    )
    FetchContent_MakeAvailable(${name})
    execute_process(COMMAND git -C "${source_dir}" rev-parse HEAD
        OUTPUT_VARIABLE populated_revision OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    if(NOT populated_revision STREQUAL revision)
        message(FATAL_ERROR "${name}: populated dependency does not match its immutable revision")
    endif()
endfunction()

set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
aster_dependency(glm https://github.com/g-truc/glm.git 0af55ccecd98d4e5a8d1fad7de25ba429d60e863)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
aster_dependency(json https://github.com/nlohmann/json.git 55f93686c01528224f448c19128836e7df245f72)
aster_dependency(cgltf https://github.com/jkuhlmann/cgltf.git 360db1a95480fe102ae9c69b27c5d101167ff5ba)
add_library(AsterGltfParser STATIC "${PROJECT_SOURCE_DIR}/third_party/Cgltf.c")
target_include_directories(AsterGltfParser SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/.cache/upstream/cgltf")
aster_dependency(stb https://github.com/nothings/stb.git 6b5799bae8a1fe3792691ef4b72ae26434c3e799)
add_library(AsterImageDecoder STATIC "${PROJECT_SOURCE_DIR}/third_party/StbImage.c")
target_include_directories(AsterImageDecoder SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/.cache/upstream/stb")
if(UNIX)
    target_link_libraries(AsterImageDecoder PRIVATE m)
endif()

aster_dependency(mikktspace https://github.com/mmikk/MikkTSpace.git 3e895b49d05ea07e4c2133156cfa94369e19e409)
add_library(AsterMikkTSpace STATIC "${PROJECT_SOURCE_DIR}/.cache/upstream/mikktspace/mikktspace.c")
target_include_directories(AsterMikkTSpace SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/.cache/upstream/mikktspace")
if(UNIX)
    target_link_libraries(AsterMikkTSpace PRIVATE m)
endif()

if(ASTER_BUILD_GRAPHICS)
    set(HTTPLIB_COMPILE ON CACHE BOOL "" FORCE)
    set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_TEST OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_WOLFSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_MBEDTLS_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_NON_BLOCKING_GETADDRINFO OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_DISABLE_MACOSX_AUTOMATIC_ROOT_CERTIFICATES ON CACHE BOOL "" FORCE)
    aster_dependency(httplib https://github.com/yhirose/cpp-httplib.git 1f59c57662156cc07bd7638b68534d90b430dff1)
    if(WIN32)
        target_compile_definitions(httplib PUBLIC _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    endif()
    aster_dependency(imgui https://github.com/ocornut/imgui.git c1e71618a602b32b56e00cd2924775acd0f4f512)
    add_library(AsterImGui STATIC
        "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/imgui.cpp"
        "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/imgui_draw.cpp"
        "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/imgui_tables.cpp"
        "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/imgui_widgets.cpp"
        "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/backends/imgui_impl_glfw.cpp")
    target_include_directories(AsterImGui SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui" "${PROJECT_SOURCE_DIR}/.cache/upstream/imgui/backends")
    target_compile_definitions(AsterImGui PRIVATE GLFW_INCLUDE_NONE)
    set(IMGUIZMO_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
    aster_dependency(imguizmo https://github.com/CedricGuillemet/ImGuizmo.git 5b473bc30438dc128520b90b688745bca85c4a91)
    target_link_libraries(imguizmo PUBLIC AsterImGui)
    target_include_directories(imguizmo SYSTEM INTERFACE "${PROJECT_SOURCE_DIR}/.cache/upstream/imguizmo/src")
    set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
    set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(ENABLE_GLSLANG_BINARIES ON CACHE BOOL "" FORCE)
    set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
    set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
    set(ENABLE_PCH OFF CACHE BOOL "" FORCE)
    set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
    aster_dependency(glslang https://github.com/KhronosGroup/glslang.git d1af4663be4afac702c852479b233a93272165b9)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    aster_dependency(glfw https://github.com/glfw/glfw.git 7b6aead9fb88b3623e3b3725ebb42670cbe4c579)
    set(VULKAN_HEADERS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
    set(VULKAN_HEADERS_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(VULKAN_HEADERS_ENABLE_MODULE OFF CACHE BOOL "" FORCE)
    aster_dependency(vulkan_headers https://github.com/KhronosGroup/Vulkan-Headers.git 015e25c3c91b70eb1a754d36fb14c4ba6ad9b0b9)
    set(NVRHI_WITH_DX12 OFF CACHE BOOL "" FORCE)
    set(NVRHI_WITH_NVAPI OFF CACHE BOOL "" FORCE)
    set(NVRHI_WITH_VULKAN ON CACHE BOOL "" FORCE)
    set(NVRHI_INSTALL OFF CACHE BOOL "" FORCE)
    aster_dependency(nvrhi https://github.com/NVIDIA-RTX/NVRHI.git 648f745142a929a1a61c91799a3be1f6969bbcf8)
    # Model the backend's real dependency, including one-pass Unix static linkers.
    target_link_libraries(nvrhi_vk PUBLIC nvrhi)
    target_link_libraries(AsterImGui PRIVATE glfw AsterSanitizers)
endif()
