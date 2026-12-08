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
