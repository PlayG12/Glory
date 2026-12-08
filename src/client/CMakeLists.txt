add_executable(glory_client
    src/main.cpp
)
target_link_libraries(glory_client PRIVATE glory::shared glory::stats glory::engine glory::net glory::render glory::characters glory::characters_client)

if(MSVC)
    target_compile_options(glory_client PRIVATE /W4 /permissive-)
    set_target_properties(glory_client PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()

add_custom_command(
    TARGET glory_client POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:glory_client>"
    COMMENT "复制 SDL3.dll 到输出目录"
)
