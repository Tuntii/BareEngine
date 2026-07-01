add_executable(BarePlayer
    main.cpp
)

target_include_directories(BarePlayer PRIVATE
    ${CMAKE_SOURCE_DIR}/editor/project
    ${CMAKE_SOURCE_DIR}/engine/ecs/include
)

target_link_libraries(BarePlayer PRIVATE BareEditorPlayMode)