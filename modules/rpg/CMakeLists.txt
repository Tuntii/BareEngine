add_library(BareEditorRpgModule STATIC
    RpgEditorModule.cpp
)

target_include_directories(BareEditorRpgModule PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/editor/plugin
    ${CMAKE_SOURCE_DIR}/editor/project
    ${CMAKE_SOURCE_DIR}/editor/play_mode
    ${CMAKE_SOURCE_DIR}/editor/tests
    ${CMAKE_SOURCE_DIR}/third_party/imgui
)

target_link_libraries(BareEditorRpgModule PUBLIC
    BareEditorPlayMode
    imgui
)