add_executable(AsterSceneTests SceneTests.cpp)
target_link_libraries(AsterSceneTests PRIVATE Aster::Aster AsterBuildOptions)
set_target_properties(AsterSceneTests PROPERTIES CXX_EXTENSIONS OFF)

set(scene_tests
    EmptyScene DefaultTag NamedEntities DistinctIdentities InvalidHandle
    DestroyEntity StaleHandle ForeignHandle ComponentRoundTrip MissingComponent
    DuplicateComponent RemoveComponent ConstAccess StableReferences MoveOnlyComponent
    ConstructorFailure ComponentDestruction SceneDestruction SnapshotOrder
    SnapshotMutation SceneIdentityAfterDestruction EntityChurn
)
foreach(test IN LISTS scene_tests)
    add_test(NAME Scene.${test} COMMAND AsterSceneTests ${test})
    set_tests_properties(Scene.${test} PROPERTIES TIMEOUT 30)
endforeach()
add_test(NAME Scene.ValidationScene COMMAND AsterSceneCheck)
set_tests_properties(Scene.ValidationScene PROPERTIES TIMEOUT 30)

add_executable(AsterMathTests MathTests.cpp)
target_link_libraries(AsterMathTests PRIVATE Aster::Aster AsterBuildOptions)
set_target_properties(AsterMathTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Scene.TransformAndCamera COMMAND AsterMathTests)
set_tests_properties(Scene.TransformAndCamera PROPERTIES TIMEOUT 30)

add_executable(AsterPersistenceTests PersistenceTests.cpp)
target_link_libraries(AsterPersistenceTests PRIVATE Aster::Aster AsterBuildOptions nlohmann_json::nlohmann_json)
set_target_properties(AsterPersistenceTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Scene.Persistence COMMAND AsterPersistenceTests)
set_tests_properties(Scene.Persistence PROPERTIES TIMEOUT 30)

add_executable(AsterEditorDocumentTests EditorDocumentTests.cpp)
target_link_libraries(AsterEditorDocumentTests PRIVATE AsterEditorCore AsterBuildOptions nlohmann_json::nlohmann_json)
set_target_properties(AsterEditorDocumentTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Editor.DocumentTransactions COMMAND AsterEditorDocumentTests)
set_tests_properties(Editor.DocumentTransactions PROPERTIES TIMEOUT 30)
add_executable(AsterProjectTests ProjectTests.cpp)
target_link_libraries(AsterProjectTests PRIVATE AsterEditorCore AsterBuildOptions nlohmann_json::nlohmann_json)
set_target_properties(AsterProjectTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Editor.ProjectPersistence COMMAND AsterProjectTests ${PROJECT_BINARY_DIR}/project-test-output)
set_tests_properties(Editor.ProjectPersistence PROPERTIES TIMEOUT 30)
add_test(NAME Tool.ValidateScene COMMAND AsterSceneTool validate ${PROJECT_SOURCE_DIR}/Examples/Validation.aster.json)
add_test(NAME Tool.InspectScene COMMAND AsterSceneTool inspect ${PROJECT_SOURCE_DIR}/Examples/Validation.aster.json)
add_test(NAME Tool.ApplyCommands COMMAND AsterSceneTool apply ${PROJECT_SOURCE_DIR}/Examples/Validation.aster.json ${PROJECT_SOURCE_DIR}/Examples/RenameCamera.commands.json)
add_test(NAME Tool.RejectMissingInput COMMAND AsterSceneTool validate ${PROJECT_SOURCE_DIR}/Examples/DoesNotExist.aster.json)
set_tests_properties(Tool.RejectMissingInput PROPERTIES WILL_FAIL TRUE)

add_executable(AsterAssetTests AssetTests.cpp)
target_link_libraries(AsterAssetTests PRIVATE Aster::Aster AsterBuildOptions nlohmann_json::nlohmann_json)
set_target_properties(AsterAssetTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Assets.GltfImport COMMAND AsterAssetTests ${PROJECT_SOURCE_DIR}/Tests/Fixtures ${PROJECT_BINARY_DIR}/asset-test-output)
set_tests_properties(Assets.GltfImport PROPERTIES TIMEOUT 30)
add_executable(AsterSceneAssetsTests SceneAssetsTests.cpp)
target_link_libraries(AsterSceneAssetsTests PRIVATE Aster::Aster AsterBuildOptions)
set_target_properties(AsterSceneAssetsTests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME Assets.SceneOwnership COMMAND AsterSceneAssetsTests ${PROJECT_SOURCE_DIR}/Tests/Fixtures ${PROJECT_BINARY_DIR}/scene-assets-test-output)
set_tests_properties(Assets.SceneOwnership PROPERTIES TIMEOUT 30)
