add_library(BareECS STATIC src/world.cpp)

target_include_directories(BareECS PUBLIC include)
target_link_libraries(BareECS PUBLIC BareCore)

add_executable(BareECSTests tests/ecs_test.cpp)
target_link_libraries(BareECSTests PRIVATE BareECS)
target_include_directories(BareECSTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)

add_test(NAME BareECSTests COMMAND BareECSTests)