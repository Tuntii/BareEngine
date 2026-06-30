add_library(BareCore STATIC
    src/log.cpp
)

target_include_directories(BareCore PUBLIC include)

add_executable(BareCoreTests tests/math_test.cpp)
target_link_libraries(BareCoreTests PRIVATE BareCore)
target_include_directories(BareCoreTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)