set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx12.cpp
)

target_include_directories(imgui PUBLIC
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

if(WIN32)
    target_link_libraries(imgui PUBLIC d3d12 dxgi d3dcompiler)
endif()

add_library(BareEditorPlayMode STATIC
    play_mode/Snapshot.cpp
    play_mode/PlayModeHost.cpp
    play_mode/ZonePlayManager.cpp
    project/Project.cpp
    project/GltfSceneImport.cpp
    project/SceneEntityDraw.cpp
    project/ZoneDefinition.cpp
    project/SpawnTable.cpp
    project/ZoneWorldSync.cpp
    project/ZoneAuthoring.cpp
    project/ItemDefinition.cpp
    project/SkillDefinition.cpp
    project/DialogDefinition.cpp
    project/QuestDefinition.cpp
    project/RpgLootTable.cpp
    project/RpgAuthoring.cpp
    project/AssetCatalog.cpp
    project/TransformUndoStack.cpp
    project/PlayerDistBuild.cpp
    plugin/EditorModuleLoader.cpp
    play_mode/RpgPlayManager.cpp
    tests/m1_checks.cpp
    tests/m2_checks.cpp
    tests/m3_checks.cpp
    tests/m4_checks.cpp
)

target_include_directories(BareEditorPlayMode PUBLIC play_mode project plugin tests)
target_compile_definitions(BareEditorPlayMode PUBLIC
    CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    BARE_SCRIPTING_OUTPUT_DIR="${CMAKE_BINARY_DIR}/scripting"
)
target_link_libraries(BareEditorPlayMode PUBLIC BareECS BareScripting BareAsset BareRender BareCore BarePhysics)
target_include_directories(BareEditorPlayMode PUBLIC
    ${CMAKE_SOURCE_DIR}/engine/asset/include
    ${CMAKE_SOURCE_DIR}/engine/render/include
    ${CMAKE_SOURCE_DIR}/engine/core/include
)
if(WIN32)
    target_link_libraries(BareEditorPlayMode PUBLIC d3d12 dxgi d3dcompiler user32 gdi32)
endif()

add_subdirectory(${CMAKE_SOURCE_DIR}/modules/rpg ${CMAKE_BINARY_DIR}/modules/rpg)
add_subdirectory(${CMAKE_SOURCE_DIR}/player ${CMAKE_BINARY_DIR}/player)

add_executable(BareEditor
    shell/main.cpp
    shell/EditorApp.cpp
)

target_include_directories(BareEditor PRIVATE shell play_mode project plugin tests)

target_link_libraries(BareEditor PRIVATE
    BareCore
    BareRender
    BareECS
    BareAsset
    BarePhysics
    BareScripting
    BareEditorPlayMode
    BareEditorRpgModule
    imgui
)

target_include_directories(BareEditor PRIVATE
    ${CMAKE_SOURCE_DIR}/engine/scripting
)

add_executable(EditorSnapshotTests tests/snapshot_test.cpp)
target_link_libraries(EditorSnapshotTests PRIVATE BareEditorPlayMode)
target_include_directories(EditorSnapshotTests PRIVATE
    play_mode
    ${CMAKE_SOURCE_DIR}/third_party
)

add_executable(EditorProjectTests tests/project_test.cpp)
target_link_libraries(EditorProjectTests PRIVATE BareEditorPlayMode)
target_include_directories(EditorProjectTests PRIVATE project ${CMAKE_SOURCE_DIR}/third_party)

add_executable(M1IntegrationTests tests/m1_integration_test.cpp)
target_link_libraries(M1IntegrationTests PRIVATE BareEditorPlayMode BareAsset)
target_include_directories(M1IntegrationTests PRIVATE
    play_mode
    project
    ${CMAKE_SOURCE_DIR}/third_party
    ${CMAKE_SOURCE_DIR}/engine/scripting
)
target_compile_definitions(M1IntegrationTests PRIVATE
    CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    BARE_SCRIPTING_OUTPUT_DIR="${CMAKE_BINARY_DIR}/scripting"
)
add_dependencies(M1IntegrationTests BareScriptingManaged)

add_executable(M2IntegrationTests tests/m2_integration_test.cpp)
target_link_libraries(M2IntegrationTests PRIVATE BareEditorPlayMode)
target_include_directories(M2IntegrationTests PRIVATE
    play_mode
    project
    ${CMAKE_SOURCE_DIR}/third_party
)

add_test(NAME EditorSnapshotTests COMMAND EditorSnapshotTests)
add_test(NAME EditorProjectTests COMMAND EditorProjectTests)
add_test(NAME M1IntegrationTests COMMAND M1IntegrationTests)
add_test(NAME M2IntegrationTests COMMAND M2IntegrationTests)

add_executable(M3IntegrationTests tests/m3_integration_test.cpp)
target_link_libraries(M3IntegrationTests PRIVATE BareEditorPlayMode)
target_include_directories(M3IntegrationTests PRIVATE
    play_mode
    project
    ${CMAKE_SOURCE_DIR}/third_party
)
add_test(NAME M3IntegrationTests COMMAND M3IntegrationTests)

add_executable(M4IntegrationTests tests/m4_integration_test.cpp)
target_link_libraries(M4IntegrationTests PRIVATE BareEditorPlayMode BareEditorRpgModule)
target_include_directories(M4IntegrationTests PRIVATE
    play_mode
    project
    plugin
    ${CMAKE_SOURCE_DIR}/third_party
)
target_compile_definitions(M4IntegrationTests PRIVATE
    CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    BARE_PLAYER_EXE_PATH="$<TARGET_FILE:BarePlayer>"
)
add_dependencies(M4IntegrationTests BarePlayer)
add_test(NAME M4IntegrationTests COMMAND M4IntegrationTests)

target_compile_definitions(BareEditor PRIVATE
    BARE_SCRIPTING_OUTPUT_DIR="${CMAKE_BINARY_DIR}/scripting"
    BARE_PLAYER_EXE_PATH="$<TARGET_FILE:BarePlayer>"
)
add_dependencies(BareEditor BarePlayer)
target_compile_definitions(BareEditorPlayMode PUBLIC
    BARE_PLAYER_EXE_PATH="$<TARGET_FILE:BarePlayer>"
)

add_dependencies(BareEditor BareScriptingManaged)

if(WIN32 AND BARE_DOTNET_HOST_DIR)
    add_custom_command(TARGET BareEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BARE_DOTNET_HOST_DIR}/nethost.dll"
            $<TARGET_FILE_DIR:BareEditor>
        VERBATIM
    )
    add_custom_command(TARGET M1IntegrationTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BARE_DOTNET_HOST_DIR}/nethost.dll"
            $<TARGET_FILE_DIR:M1IntegrationTests>
        VERBATIM
    )
endif()

if(WIN32)
    target_link_libraries(BareEditor PRIVATE
        d3d12
        dxgi
        d3dcompiler
        user32
        gdi32
        comdlg32
    )
endif()