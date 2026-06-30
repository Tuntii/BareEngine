add_library(BareCore STATIC
    src/log.cpp
    simd/math_avx2.cpp
)

target_include_directories(BareCore PUBLIC include)

if(MSVC)
    target_compile_options(BareCore PRIVATE /arch:AVX2)
endif()

add_executable(BareCoreTests tests/math_test.cpp)
target_link_libraries(BareCoreTests PRIVATE BareCore)
target_include_directories(BareCoreTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)