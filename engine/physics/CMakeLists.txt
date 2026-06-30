add_library(BarePhysics STATIC
    src/heightmap.cpp
    src/portal_trigger.cpp
)

target_include_directories(BarePhysics PUBLIC include)
target_link_libraries(BarePhysics PUBLIC BareCore)

add_executable(BarePhysicsTests
    tests/heightmap_test.cpp
)
target_sources(BarePhysicsTests PRIVATE tests/portal_trigger_test.cpp)
target_link_libraries(BarePhysicsTests PRIVATE BarePhysics)
target_include_directories(BarePhysicsTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_definitions(BarePhysicsTests PRIVATE CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

add_test(NAME BarePhysicsTests COMMAND BarePhysicsTests)