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
)

target_include_directories(BareEditorPlayMode PUBLIC play_mode)
target_link_libraries(BareEditorPlayMode PUBLIC BareECS)

add_executable(BareEditor
    shell/main.cpp
    shell/EditorApp.cpp
)

target_include_directories(BareEditor PRIVATE shell play_mode)

target_link_libraries(BareEditor PRIVATE
    BareCore
    BareRender
    BareECS
    BareScripting
    BareEditorPlayMode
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

add_test(NAME EditorSnapshotTests COMMAND EditorSnapshotTests)

target_compile_definitions(BareEditor PRIVATE
    BARE_SCRIPTING_OUTPUT_DIR="${CMAKE_BINARY_DIR}/scripting"
)

add_dependencies(BareEditor BareScriptingManaged)

if(WIN32 AND BARE_DOTNET_HOST_DIR)
    add_custom_command(TARGET BareEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BARE_DOTNET_HOST_DIR}/nethost.dll"
            $<TARGET_FILE_DIR:BareEditor>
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
    )
endif()