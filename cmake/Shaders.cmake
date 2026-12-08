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

foreach(stage IN ITEMS vert frag)
    if(stage STREQUAL "vert")
        set(symbol AsterToneMapVertexShader)
    else()
        set(symbol AsterToneMapFragmentShader)
    endif()
    set(output "${PROJECT_BINARY_DIR}/generated/${symbol}.h")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${PROJECT_BINARY_DIR}/generated"
        COMMAND $<TARGET_FILE:glslang-standalone> -V --target-env vulkan1.2
            --vn ${symbol} -o "${output}" "${PROJECT_SOURCE_DIR}/Shaders/ToneMap.${stage}"
        DEPENDS glslang-standalone "${PROJECT_SOURCE_DIR}/Shaders/ToneMap.${stage}"
        VERBATIM)
    target_sources(AsterGraphics PRIVATE "${output}")
endforeach()
