# Binary distribution is pinned independently of the Vulkan headers used to
# compile Aster. No system-wide Vulkan SDK or private MoltenVK API is required.
set(ASTER_RUNTIME_NATIVE_JSON "[]")
if(APPLE)
    option(ASTER_BUNDLE_MOLTENVK "Bundle the pinned macOS MoltenVK runtime" ON)
    if(ASTER_BUNDLE_MOLTENVK)
        if(CMAKE_OSX_DEPLOYMENT_TARGET AND CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS 12.0)
            message(FATAL_ERROR "Bundled MoltenVK requires a macOS deployment target of at least 12.0")
        endif()
        find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
        set(ASTER_MOLTENVK_ROOT "${PROJECT_SOURCE_DIR}/.tools/MoltenVK-v1.4.2")
        execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/FetchMoltenVK.py" "${ASTER_MOLTENVK_ROOT}"
            COMMAND_ERROR_IS_FATAL ANY)
        set(ASTER_MOLTENVK_LIBRARY "${ASTER_MOLTENVK_ROOT}/libMoltenVK.dylib")
        file(SHA256 "${ASTER_MOLTENVK_LIBRARY}" aster_moltenvk_hash)
        set(ASTER_RUNTIME_NATIVE_JSON "[{\"path\":\"libMoltenVK.dylib\",\"sha256\":\"${aster_moltenvk_hash}\"}]")
        install(FILES "${ASTER_MOLTENVK_LIBRARY}" DESTINATION bin COMPONENT AsterRuntime)
    endif()
endif()

function(aster_attach_mac_runtime target)
    if(APPLE AND ASTER_BUNDLE_MOLTENVK)
        # A phony dependency also restores a deleted library when the executable
        # itself is already up to date. TARGET_FILE_DIR does not add a reverse
        # dependency under CMP0112 (NEW in this project).
        add_custom_target(${target}MacRuntime
            COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${target}>"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ASTER_MOLTENVK_LIBRARY}" "$<TARGET_FILE_DIR:${target}>/libMoltenVK.dylib"
            VERBATIM)
        add_dependencies(${target} ${target}MacRuntime)
    endif()
endfunction()
