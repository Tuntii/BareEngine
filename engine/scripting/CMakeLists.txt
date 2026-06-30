add_library(BareScripting STATIC
    CoreCLRHost.cpp
    NativeWorldBridge.cpp
    ScriptRuntime.cpp
)

target_include_directories(BareScripting PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/abi
)

target_link_libraries(BareScripting PUBLIC BareCore BareECS)

set(BARE_SCRIPTING_OUTPUT_DIR ${CMAKE_BINARY_DIR}/scripting)

if(WIN32)
    file(GLOB DOTNET_HOST_PACKS
        "$ENV{ProgramFiles}/dotnet/packs/Microsoft.NETCore.App.Host.win-x64/8.*")
    if(DOTNET_HOST_PACKS)
        list(SORT DOTNET_HOST_PACKS ORDER DESCENDING)
        list(GET DOTNET_HOST_PACKS 0 BARE_DOTNET_HOST_PACK)
        set(BARE_DOTNET_HOST_DIR "${BARE_DOTNET_HOST_PACK}/runtimes/win-x64/native")
    elseif(DEFINED ENV{DOTNET_ROOT})
        file(GLOB DOTNET_HOST_PACKS
            "$ENV{DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.win-x64/8.*")
        list(SORT DOTNET_HOST_PACKS ORDER DESCENDING)
        list(GET DOTNET_HOST_PACKS 0 BARE_DOTNET_HOST_PACK)
        set(BARE_DOTNET_HOST_DIR "${BARE_DOTNET_HOST_PACK}/runtimes/win-x64/native")
    endif()

    if(NOT BARE_DOTNET_HOST_DIR OR NOT EXISTS "${BARE_DOTNET_HOST_DIR}/nethost.lib")
        message(FATAL_ERROR
            "Could not find nethost.lib. Install the .NET 8 SDK or set DOTNET_ROOT.")
    endif()

    target_include_directories(BareScripting PRIVATE
        ${CMAKE_SOURCE_DIR}/third_party/dotnet-host/include
    )
    target_link_libraries(BareScripting PRIVATE
        "${BARE_DOTNET_HOST_DIR}/nethost.lib"
    )

    set(BARE_DOTNET_HOST_DIR "${BARE_DOTNET_HOST_DIR}" PARENT_SCOPE)
endif()

add_custom_target(BareScriptingManaged
    COMMAND ${CMAKE_COMMAND} -E make_directory "${BARE_SCRIPTING_OUTPUT_DIR}"
    COMMAND dotnet build "${CMAKE_SOURCE_DIR}/samples/hello_script/HelloScript.csproj"
        --configuration $<IF:$<CONFIG:Debug>,Debug,Release>
        --output "${BARE_SCRIPTING_OUTPUT_DIR}"
    COMMAND dotnet build "${CMAKE_SOURCE_DIR}/samples/move_script/MoveScript.csproj"
        --configuration $<IF:$<CONFIG:Debug>,Debug,Release>
        --output "${BARE_SCRIPTING_OUTPUT_DIR}"
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Building managed script assemblies"
    VERBATIM
)

add_executable(BareScriptingTests tests/scripting_test.cpp)
target_link_libraries(BareScriptingTests PRIVATE BareScripting)
target_include_directories(BareScriptingTests PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_definitions(BareScriptingTests PRIVATE
    BARE_SCRIPTING_OUTPUT_DIR="${BARE_SCRIPTING_OUTPUT_DIR}"
)
add_dependencies(BareScriptingTests BareScriptingManaged)

if(WIN32)
    add_custom_command(TARGET BareScriptingTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BARE_DOTNET_HOST_DIR}/nethost.dll"
            $<TARGET_FILE_DIR:BareScriptingTests>
        VERBATIM
    )
    add_test(NAME BareScriptingTests COMMAND BareScriptingTests)
endif()