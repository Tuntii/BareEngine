add_library(BareAsset STATIC
    src/gltf_importer.cpp
)

target_include_directories(BareAsset PUBLIC include)
target_include_directories(BareAsset PUBLIC ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(BareAsset PUBLIC BareCore)

add_executable(BareAssetTests tests/gltf_importer_test.cpp)
target_link_libraries(BareAssetTests PRIVATE BareAsset)
target_include_directories(BareAssetTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_definitions(BareAssetTests PRIVATE CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME BareAssetTests COMMAND BareAssetTests)