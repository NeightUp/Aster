cmake_minimum_required(VERSION 3.25)
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET AND NOT DEFINED ENV{MACOSX_DEPLOYMENT_TARGET})
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
endif()
project(Aster VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
option(ASTER_WARNINGS_AS_ERRORS "Treat Aster compiler warnings as errors" ON)
option(ASTER_ENABLE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
option(ASTER_ENABLE_THREAD_SANITIZER "Enable Linux ThreadSanitizer for development checks" OFF)
option(ASTER_BUILD_GRAPHICS "Build GLFW/NVRHI Vulkan runtime" ON)
option(ASTER_RUN_GPU_TESTS "Register hardware-dependent GPU tests" OFF)
option(ASTER_STATIC_MINGW_RUNTIME "Link compiler runtimes statically into MinGW applications and tools" ON)
option(ASTER_STATIC_MSVC_RUNTIME "Use the static MSVC compiler runtime throughout Aster and its dependencies" ON)
if(MSVC)
    if(ASTER_STATIC_MSVC_RUNTIME)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)
    else()
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        set(USE_MSVC_RUNTIME_LIBRARY_DLL ON CACHE BOOL "" FORCE)
    endif()
endif()
if(ASTER_RUN_GPU_TESTS AND NOT ASTER_BUILD_GRAPHICS)
    message(FATAL_ERROR "ASTER_RUN_GPU_TESTS requires ASTER_BUILD_GRAPHICS=ON")
endif()
if(ASTER_ENABLE_THREAD_SANITIZER)
    if(ASTER_ENABLE_SANITIZERS)
        message(FATAL_ERROR "ThreadSanitizer cannot be combined with address/undefined sanitizers")
    endif()
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "Aster ThreadSanitizer requires 64-bit Linux with Clang or GCC")
    endif()
endif()
# Enable at the common directory scope before GLFW can enable it inside the
# dependency function. Otherwise CMake's Objective-C compile rules stay local.
if(APPLE AND ASTER_BUILD_GRAPHICS)
    enable_language(OBJC)
endif()
include(cmake/Dependencies.cmake)
include(cmake/WindowsApplication.cmake)

add_library(AsterBuildOptions INTERFACE)
add_library(AsterSanitizers INTERFACE)
target_link_libraries(AsterBuildOptions INTERFACE AsterSanitizers)
if(MSVC)
    target_compile_options(AsterBuildOptions INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:/W4;/permissive-;/EHsc>")
    if(ASTER_WARNINGS_AS_ERRORS)
        target_compile_options(AsterBuildOptions INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:/WX>")
    endif()
else()
    target_compile_options(AsterBuildOptions INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wshadow>")
    if(ASTER_WARNINGS_AS_ERRORS)
        target_compile_options(AsterBuildOptions INTERFACE "$<$<COMPILE_LANGUAGE:C,CXX>:-Werror>")
    endif()
endif()
if(ASTER_ENABLE_SANITIZERS)
    if(WIN32 OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "Aster sanitizers currently require Clang or GCC on Linux/macOS")
    endif()
    target_compile_options(AsterSanitizers INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(AsterSanitizers INTERFACE -fsanitize=address,undefined)
endif()
if(ASTER_ENABLE_THREAD_SANITIZER)
    target_compile_options(AsterSanitizers INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(AsterSanitizers INTERFACE -fsanitize=thread)
endif()
target_link_libraries(AsterGltfParser PRIVATE AsterSanitizers)
target_link_libraries(AsterImageDecoder PRIVATE AsterSanitizers)
target_link_libraries(AsterMikkTSpace PRIVATE AsterSanitizers)
target_link_libraries(Jolt PRIVATE AsterSanitizers)
target_link_libraries(AsterLua PRIVATE AsterSanitizers)
target_link_libraries(AsterMiniaudio PRIVATE AsterSanitizers)

add_library(Aster STATIC
    Aster/src/Aster/Core/UUID.cpp
    Aster/src/Aster/Core/ExecutablePath.cpp
    Aster/src/Aster/Core/CommandLine.cpp
    Aster/src/Aster/Runtime/GamePackage.cpp
    Aster/src/Aster/Runtime/RuntimeLayout.cpp
    Aster/src/Aster/Input/InputState.cpp
    Aster/src/Aster/Scene/Scene.cpp
    Aster/src/Aster/Scene/TransformComponent.cpp
    Aster/src/Aster/Scene/CameraComponent.cpp
    Aster/src/Aster/Scene/SceneCamera.cpp
    Aster/src/Aster/Scene/SceneSerializer.cpp
    Aster/src/Aster/Scene/Prefab.cpp
    Aster/src/Aster/Scene/SceneLighting.cpp
    Aster/src/Aster/Scene/ShadowCamera.cpp
    Aster/src/Aster/Renderer/DrawOrder.cpp
    Aster/src/Aster/Physics/PhysicsScene.cpp
    Aster/src/Aster/Physics/PhysicsWorld.cpp
    Aster/src/Aster/Scripting/GameStorage.cpp
    Aster/src/Aster/Scripting/ScriptWorld.cpp
    Aster/src/Aster/Scripting/ScriptComponent.cpp
    Aster/src/Aster/Assets/GltfImporter.cpp
    Aster/src/Aster/Assets/GltfJSON.cpp
    Aster/src/Aster/Assets/ImageDecoder.cpp
    Aster/src/Aster/Assets/ImageMipChain.cpp
    Aster/src/Aster/Assets/EnvironmentMap.cpp
    Aster/src/Aster/Assets/EnvironmentPrefilter.cpp
    Aster/src/Aster/Assets/TangentGenerator.cpp
    Aster/src/Aster/Assets/AssetPath.cpp
    Aster/src/Aster/Audio/AudioClip.cpp
    Aster/src/Aster/Audio/AudioEngine.cpp
    Aster/src/Aster/Audio/AudioSourceComponent.cpp
    Aster/src/Aster/Audio/AudioWorld.cpp
    Aster/src/Aster/Assets/SceneAssets.cpp
)
add_library(Aster::Aster ALIAS Aster)
target_include_directories(Aster PUBLIC Aster/src)
target_compile_features(Aster PUBLIC cxx_std_20)
target_link_libraries(Aster PUBLIC glm::glm)
target_link_libraries(Aster PRIVATE AsterBuildOptions)
if(WIN32)
    target_link_libraries(Aster PRIVATE shell32)
endif()
target_link_libraries(Aster PRIVATE nlohmann_json::nlohmann_json)
target_link_libraries(Aster PRIVATE AsterGltfParser AsterImageDecoder AsterMikkTSpace Jolt AsterLua AsterMiniaudio)
set_target_properties(Aster PROPERTIES CXX_EXTENSIONS OFF)

add_executable(AsterSceneCheck Tests/ValidationScene.cpp)
aster_windows_application(AsterSceneCheck)
target_link_libraries(AsterSceneCheck PRIVATE Aster::Aster AsterBuildOptions)
set_target_properties(AsterSceneCheck PROPERTIES CXX_EXTENSIONS OFF)

add_library(AsterEditorCore STATIC Editor/src/Aster/Editor/SceneDocument.cpp Editor/src/Aster/Editor/ProjectDocument.cpp Editor/src/Aster/Editor/ProjectCreation.cpp Editor/src/Aster/Editor/ScenePicking.cpp Editor/src/Aster/Editor/AgentController.cpp Editor/src/Aster/Editor/PlaySession.cpp Editor/src/Aster/Editor/ExportPlan.cpp)
target_include_directories(AsterEditorCore PUBLIC Editor/src)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/ToolProcess.cpp)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/ExportJob.cpp)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/ProjectAssets.cpp)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/ViewportImage.cpp)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/ProjectPrefab.cpp)
target_sources(AsterEditorCore PRIVATE Editor/src/Aster/Editor/EditorSceneSnapshot.cpp)
target_link_libraries(AsterEditorCore PUBLIC Aster::Aster nlohmann_json::nlohmann_json PRIVATE AsterBuildOptions)
set_target_properties(AsterEditorCore PROPERTIES CXX_EXTENSIONS OFF)
add_executable(AsterSceneTool tools/SceneTool.cpp)
aster_windows_application(AsterSceneTool)
target_link_libraries(AsterSceneTool PRIVATE AsterEditorCore AsterBuildOptions nlohmann_json::nlohmann_json)
if(MINGW AND ASTER_STATIC_MINGW_RUNTIME)
    target_link_options(AsterSceneTool PRIVATE -static)
endif()
set_target_properties(AsterSceneTool PROPERTIES CXX_EXTENSIONS OFF)

if(ASTER_BUILD_GRAPHICS OR BUILD_TESTING)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    set(aster_branding_dir "${PROJECT_BINARY_DIR}/generated/EditorBranding")
    set(aster_branding_source "${PROJECT_SOURCE_DIR}/Editor/Resources/Branding/AsterMark.svg")
    add_custom_command(OUTPUT "${aster_branding_dir}/AsterBranding.generated.h" "${aster_branding_dir}/AsterEditor.ico" "${aster_branding_dir}/AsterMark.png"
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/GenerateEditorBranding.py" "${aster_branding_source}" "${aster_branding_dir}"
        DEPENDS "${aster_branding_source}" "${PROJECT_SOURCE_DIR}/tools/GenerateEditorBranding.py" VERBATIM)
    add_custom_target(AsterEditorBrandAssets DEPENDS "${aster_branding_dir}/AsterBranding.generated.h" "${aster_branding_dir}/AsterEditor.ico" "${aster_branding_dir}/AsterMark.png")
    # Pure ImGui panels can be tested without a platform or graphics backend.
    add_library(AsterEditorPanels STATIC Editor/src/Aster/Editor/HierarchyPanel.cpp)
    target_sources(AsterEditorPanels PRIVATE Editor/src/Aster/Editor/GameplayFocus.cpp)
    target_sources(AsterEditorPanels PRIVATE Editor/src/Aster/Editor/TextWidgets.cpp)
    target_sources(AsterEditorPanels PRIVATE Editor/src/Aster/Editor/InspectorSections.cpp)
    target_sources(AsterEditorPanels PRIVATE Editor/src/Aster/Editor/ViewportTools.cpp Editor/src/Aster/Editor/ViewportGuides.cpp)
    target_link_libraries(AsterEditorPanels PUBLIC AsterEditorCore AsterImGui PRIVATE AsterBuildOptions)
    set_target_properties(AsterEditorPanels PROPERTIES CXX_EXTENSIONS OFF)
    # Preferences and dock geometry need ImGui core, but no platform/GPU backend.
    add_library(AsterEditorPreferences STATIC Editor/src/Aster/Editor/EditorLayout.cpp Editor/src/Aster/Editor/EditorWorkspace.cpp)
    target_sources(AsterEditorPreferences PRIVATE Editor/src/Aster/Editor/RecentProjects.cpp)
    target_sources(AsterEditorPreferences PRIVATE Editor/src/Aster/Editor/EditorAppearance.cpp Editor/src/Aster/Editor/EditorChrome.cpp)
    target_sources(AsterEditorPreferences PRIVATE Editor/src/Aster/Editor/EditorBranding.cpp)
    add_dependencies(AsterEditorPreferences AsterEditorBrandAssets)
    target_include_directories(AsterEditorPreferences PRIVATE "${aster_branding_dir}")
    target_include_directories(AsterEditorPreferences PUBLIC Editor/src)
    target_link_libraries(AsterEditorPreferences PUBLIC Aster::Aster AsterImGui PRIVATE AsterBuildOptions nlohmann_json::nlohmann_json)
    set_target_properties(AsterEditorPreferences PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(httplib PRIVATE AsterSanitizers)
    add_library(AsterEditorAgent STATIC Editor/src/Aster/Editor/AgentServer.cpp)
    target_link_libraries(AsterEditorAgent PUBLIC AsterEditorCore PRIVATE AsterBuildOptions httplib::httplib nlohmann_json::nlohmann_json)
    set_target_properties(AsterEditorAgent PROPERTIES CXX_EXTENSIONS OFF)
endif()
if(ASTER_BUILD_GRAPHICS)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    include(cmake/MacRuntime.cmake)
    include(cmake/EditorFont.cmake)
    add_library(AsterGraphics STATIC
        Aster/src/Aster/Platform/Window.cpp
        Aster/src/Aster/Renderer/SceneRenderer.cpp
        Aster/src/Aster/Renderer/AmbientOcclusion.cpp
        Aster/src/Aster/Renderer/MeshPreview.cpp
        Aster/src/Aster/Renderer/EnvironmentTextures.cpp
        Aster/src/Aster/Renderer/SkyRenderer.cpp
        Aster/src/Aster/Renderer/ToneMapper.cpp
        Aster/src/Aster/Renderer/VulkanLibrary.cpp
        Aster/src/Aster/Renderer/VulkanContext.cpp)
    include(cmake/Shaders.cmake)
    target_link_libraries(AsterGraphics PUBLIC Aster::Aster PRIVATE
        AsterBuildOptions glfw nvrhi_vk Vulkan::Headers ${CMAKE_DL_LIBS})
    # Public renderer headers expose NVRHI; keep its core after the backend for
    # one-pass static linkers while propagating its include requirements.
    target_link_libraries(AsterGraphics PUBLIC nvrhi)
    target_compile_definitions(AsterGraphics PRIVATE
        VK_NO_PROTOTYPES VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1 GLFW_INCLUDE_VULKAN GLFW_INCLUDE_NONE NOMINMAX)
    set_target_properties(AsterGraphics PROPERTIES CXX_EXTENSIONS OFF)
    add_executable(AsterRuntime Runtime/Main.cpp)
    aster_windows_application(AsterRuntime)
    aster_attach_mac_runtime(AsterRuntime)
    target_link_libraries(AsterRuntime PRIVATE AsterGraphics AsterBuildOptions)
    if(MINGW AND ASTER_STATIC_MINGW_RUNTIME)
        target_link_options(AsterRuntime PRIVATE -static)
    endif()
    install(TARGETS AsterRuntime RUNTIME DESTINATION bin COMPONENT AsterRuntime)
    set(ASTER_RUNTIME_STATIC_MINGW false)
    set(ASTER_RUNTIME_STATIC_MSVC false)
    set(ASTER_RUNTIME_TOOLCHAIN native)
    if(MINGW)
        set(ASTER_RUNTIME_TOOLCHAIN MinGW)
    elseif(MSVC)
        set(ASTER_RUNTIME_TOOLCHAIN MSVC)
    endif()
    if(MINGW AND ASTER_STATIC_MINGW_RUNTIME)
        set(ASTER_RUNTIME_STATIC_MINGW true)
    endif()
    if(MSVC AND ASTER_STATIC_MSVC_RUNTIME)
        set(ASTER_RUNTIME_STATIC_MSVC true)
    endif()
    configure_file(cmake/RuntimeInfo.cmake.in runtime-install/RuntimeInfo.configured.cmake @ONLY)
    file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/runtime-install/$<CONFIG>/RuntimeInfo.cmake"
        INPUT "${PROJECT_BINARY_DIR}/runtime-install/RuntimeInfo.configured.cmake")
    install(SCRIPT "${PROJECT_BINARY_DIR}/runtime-install/$<CONFIG>/RuntimeInfo.cmake" COMPONENT AsterRuntime)
    install(DIRECTORY third_party/licenses DESTINATION notices COMPONENT AsterRuntime)
    install(FILES third_party/README.md DESTINATION notices COMPONENT AsterRuntime)
    add_library(AsterEditorUI STATIC Editor/src/Aster/Editor/GuiRenderer.cpp Editor/src/Aster/Editor/SceneViewport.cpp Editor/src/Aster/Editor/TransformGizmo.cpp)
    target_link_libraries(AsterEditorUI PUBLIC AsterEditorPreferences)
    set_target_properties(AsterEditorUI PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(AsterEditorUI PUBLIC AsterGraphics AsterEditorPanels AsterEditorCore AsterImGui imguizmo nvrhi PRIVATE AsterBuildOptions nlohmann_json::nlohmann_json)
    target_include_directories(AsterEditorUI PRIVATE "${PROJECT_BINARY_DIR}/generated")
    add_executable(AsterEditor Editor/Main.cpp Editor/EntryPoint.cpp)
    if(WIN32)
        enable_language(RC)
        set_target_properties(AsterEditor PROPERTIES WIN32_EXECUTABLE TRUE)
        file(GENERATE OUTPUT "${aster_branding_dir}/AsterEditor.rc" CONTENT "#pragma code_page(65001)\n101 ICON \"${aster_branding_dir}/AsterEditor.ico\"\n")
        target_sources(AsterEditor PRIVATE "${aster_branding_dir}/AsterEditor.rc")
        set_property(SOURCE "${aster_branding_dir}/AsterEditor.rc" APPEND PROPERTY OBJECT_DEPENDS "${aster_branding_dir}/AsterEditor.ico")
    endif()
    add_dependencies(AsterEditor AsterEditorBrandAssets)
    aster_windows_application(AsterEditor)
    add_dependencies(AsterEditor AsterRuntime AsterSceneTool)
    execute_process(COMMAND "${Python3_EXECUTABLE}" -c
        "import json,sys;print(json.dumps(dict(format='aster.export.tools',version=1,cmake=sys.argv[1],python=sys.argv[2],exporter=sys.argv[3],buildDirectory=sys.argv[4],configuration='$<CONFIG>',sceneTool='$<TARGET_FILE_NAME:AsterSceneTool>')))"
        "${CMAKE_COMMAND}" "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/ExportGame.py" "${PROJECT_BINARY_DIR}"
        OUTPUT_VARIABLE aster_export_tools COMMAND_ERROR_IS_FATAL ANY)
    file(GENERATE OUTPUT "$<TARGET_FILE_DIR:AsterEditor>/EditorResources/ExportTools.json" CONTENT "${aster_export_tools}")
    target_sources(AsterEditorUI PRIVATE Editor/src/Aster/Editor/ExportPreview.cpp)
    target_sources(AsterEditorUI PRIVATE Editor/src/Aster/Editor/AssetBrowser.cpp)
    target_sources(AsterEditorUI PRIVATE Editor/src/Aster/Editor/NativeProjectDialogs.cpp)
    target_link_libraries(AsterEditorUI PRIVATE nfd glfw)
    if(WIN32)
        target_link_libraries(AsterEditorUI PRIVATE ole32 uuid shell32 user32)
    elseif(UNIX AND NOT APPLE)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(ASTER_EDITOR_GTK REQUIRED IMPORTED_TARGET gtk+-3.0)
        target_link_libraries(AsterEditorUI PRIVATE PkgConfig::ASTER_EDITOR_GTK)
    endif()
    aster_attach_mac_runtime(AsterEditor)
    aster_attach_editor_font(AsterEditor)
    add_custom_command(TARGET AsterEditor POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:AsterEditor>/EditorResources/Branding"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${aster_branding_dir}/AsterEditor.ico" "${aster_branding_dir}/AsterMark.png" "${aster_branding_source}" "$<TARGET_FILE_DIR:AsterEditor>/EditorResources/Branding" VERBATIM)
    target_sources(AsterEditorUI PRIVATE Editor/src/Aster/Editor/EditorApplication.cpp)
    set_target_properties(AsterEditor PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(AsterEditor PRIVATE AsterEditorUI AsterEditorAgent AsterBuildOptions nlohmann_json::nlohmann_json)
    if(MINGW AND ASTER_STATIC_MINGW_RUNTIME)
        target_link_options(AsterEditor PRIVATE -static)
    endif()
    foreach(stage IN ITEMS vert frag)
        if(stage STREQUAL "vert")
            set(symbol AsterGuiVertexShader)
        else()
            set(symbol AsterGuiFragmentShader)
        endif()
        set(output "${PROJECT_BINARY_DIR}/generated/${symbol}.h")
        add_custom_command(OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
            COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2 --vn ${symbol} -o "${output}" "${PROJECT_SOURCE_DIR}/Shaders/Gui.${stage}"
            DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/Gui.${stage}" VERBATIM)
        target_sources(AsterEditorUI PRIVATE "${output}")
    endforeach()
    if(BUILD_TESTING AND ASTER_RUN_GPU_TESTS)
        add_test(NAME Graphics.Readback COMMAND AsterRuntime --gpu-test)
        set_tests_properties(Graphics.Readback PROPERTIES LABELS "GPU" TIMEOUT 60)
    endif()
endif()

if(BUILD_TESTING)
    add_subdirectory(Tests)
endif()
