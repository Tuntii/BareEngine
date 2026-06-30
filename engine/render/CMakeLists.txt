add_library(BareRender STATIC
    src/dx12_device.cpp
)

target_include_directories(BareRender PUBLIC include)
target_link_libraries(BareRender PUBLIC BareCore)

if(WIN32)
    target_link_libraries(BareRender PUBLIC d3d12 dxgi d3dcompiler)
endif()

add_executable(BareRenderTests tests/render_test.cpp)
target_link_libraries(BareRenderTests PRIVATE BareRender)
target_include_directories(BareRenderTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)

add_test(NAME BareRenderTests COMMAND BareRenderTests)