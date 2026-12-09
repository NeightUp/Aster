set(aster_shader_headers)
foreach(stage IN ITEMS vert frag)
    if(stage STREQUAL "vert")
        set(symbol AsterMeshVertexShader)
    else()
        set(symbol AsterMeshFragmentShader)
    endif()
    set(output "${PROJECT_BINARY_DIR}/generated/${symbol}.h")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
        COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2
            --vn ${symbol} -o "${output}" "${PROJECT_SOURCE_DIR}/Shaders/Mesh.${stage}"
        DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/Mesh.${stage}" "${PROJECT_SOURCE_DIR}/Shaders/MeshCommon.glsl"
        VERBATIM)
    list(APPEND aster_shader_headers "${output}")
endforeach()
target_sources(AsterGraphics PRIVATE ${aster_shader_headers})
target_include_directories(AsterGraphics PRIVATE "${PROJECT_BINARY_DIR}/generated")

set(aster_shadow_output "${PROJECT_BINARY_DIR}/generated/AsterShadowFragmentShader.h")
add_custom_command(OUTPUT "${aster_shadow_output}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
    COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2
        --vn AsterShadowFragmentShader -o "${aster_shadow_output}" "${PROJECT_SOURCE_DIR}/Shaders/Shadow.frag"
    DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/Shadow.frag" "${PROJECT_SOURCE_DIR}/Shaders/MeshCommon.glsl"
    VERBATIM)
target_sources(AsterGraphics PRIVATE "${aster_shadow_output}")

foreach(aster_ambient_pass IN ITEMS Ambient AmbientFilter)
    set(aster_ambient_symbol Aster${aster_ambient_pass}FragmentShader)
    set(aster_ambient_output "${PROJECT_BINARY_DIR}/generated/${aster_ambient_symbol}.h")
    add_custom_command(OUTPUT "${aster_ambient_output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
        COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2
            --vn ${aster_ambient_symbol} -o "${aster_ambient_output}" "${PROJECT_SOURCE_DIR}/Shaders/${aster_ambient_pass}.frag"
        DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/${aster_ambient_pass}.frag" "${PROJECT_SOURCE_DIR}/Shaders/AmbientCommon.glsl"
        VERBATIM)
    target_sources(AsterGraphics PRIVATE "${aster_ambient_output}")
endforeach()

foreach(pass IN ITEMS ToneMap Sky)
    foreach(stage IN ITEMS vert frag)
        if(stage STREQUAL "vert")
            set(symbol Aster${pass}VertexShader)
        else()
            set(symbol Aster${pass}FragmentShader)
        endif()
        set(output "${PROJECT_BINARY_DIR}/generated/${symbol}.h")
        add_custom_command(OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
            COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2
                --vn ${symbol} -o "${output}" "${PROJECT_SOURCE_DIR}/Shaders/${pass}.${stage}"
            DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/${pass}.${stage}"
            VERBATIM)
        target_sources(AsterGraphics PRIVATE "${output}")
    endforeach()
endforeach()
