add_executable(glory_server
    src/main.cpp
    src/console.cpp
    src/game_server.cpp
)
target_link_libraries(glory_server PRIVATE glory::shared glory::stats glory::engine glory::net glory::characters)

if(MSVC)
    target_compile_options(glory_server PRIVATE /W4 /permissive-)
    set_target_properties(glory_server PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()
