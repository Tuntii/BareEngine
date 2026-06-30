add_subdirectory(core)
add_subdirectory(ecs)
add_subdirectory(asset)
add_subdirectory(render)
add_subdirectory(scripting)

if(BARE_DOTNET_HOST_DIR)
    set(BARE_DOTNET_HOST_DIR "${BARE_DOTNET_HOST_DIR}" PARENT_SCOPE)
endif()