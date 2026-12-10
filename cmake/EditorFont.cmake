# Editor data only. The runtime install component never copies this font.
set(ASTER_EDITOR_FONT_ROOT "${PROJECT_SOURCE_DIR}/.tools/NotoSansCJK-2.004")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/FetchEditorFont.py" "${ASTER_EDITOR_FONT_ROOT}"
    COMMAND_ERROR_IS_FATAL ANY)
set(ASTER_EDITOR_FONT_FILE "${ASTER_EDITOR_FONT_ROOT}/NotoSansCJKsc-Regular.otf")

function(aster_attach_editor_font target)
    add_custom_target(${target}EditorFont
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${target}>/EditorResources"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ASTER_EDITOR_FONT_FILE}" "$<TARGET_FILE_DIR:${target}>/EditorResources/NotoSansCJKsc-Regular.otf"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/third_party/licenses/NotoSansCJK.txt" "$<TARGET_FILE_DIR:${target}>/EditorResources/NotoSansCJK.txt"
        VERBATIM)
    add_dependencies(${target} ${target}EditorFont)
endfunction()
