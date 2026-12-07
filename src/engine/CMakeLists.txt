add_library(glory_engine STATIC
    src/log.cpp
)
target_include_directories(glory_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(glory_engine PUBLIC glory::shared)
add_library(glory::engine ALIAS glory_engine)

add_library(glory_net STATIC
    src/net.cpp
)
target_include_directories(glory_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(glory_net PUBLIC glory::engine enet::enet_static)
add_library(glory::net ALIAS glory_net)

add_library(glory_render STATIC
    src/render.cpp
    src/text.cpp
)
target_include_directories(glory_render PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(glory_render PRIVATE "${GLORY_STB_DIR}")
target_link_libraries(glory_render PUBLIC glory::engine SDL3::SDL3)
add_library(glory::render ALIAS glory_render)

if(MSVC)
    target_compile_options(glory_engine PRIVATE /W4 /permissive-)
    target_compile_options(glory_net PRIVATE /W4 /permissive-)
    target_compile_options(glory_render PRIVATE /W4 /permissive-)
endif()
