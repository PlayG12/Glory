# 角色共享元数据 + 服务器技能纯逻辑（不依赖 SDL，客户端与服务器均可链接）
add_library(glory_characters STATIC
    src/registry.cpp
    src/gloryn/gloryn.cpp
    src/gloryn/gloryn_server.cpp
    src/gloryn/gloryn_character.cpp
    src/meilun/meilun.cpp
    src/meilun/meilun_server.cpp
    src/meilun/meilun_character.cpp
    src/raine/raine.cpp
    src/raine/raine_server.cpp
    src/raine/raine_character.cpp
    src/panyue/panyue.cpp
    src/panyue/panyue_server.cpp
    src/panyue/panyue_character.cpp
)
target_include_directories(glory_characters PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(glory_characters PUBLIC glory::shared glory::stats)
add_library(glory::characters ALIAS glory_characters)

# 角色客户端特效（依赖渲染，仅客户端链接）
add_library(glory_characters_client STATIC
    src/registry_client.cpp
    src/gloryn/gloryn_client.cpp
    src/gloryn/gloryn_client_character.cpp
    src/meilun/meilun_client.cpp
    src/meilun/meilun_client_character.cpp
    src/raine/raine_client.cpp
    src/raine/raine_client_character.cpp
    src/panyue/panyue_client.cpp
    src/panyue/panyue_client_character.cpp
)
target_include_directories(glory_characters_client PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(glory_characters_client PUBLIC glory::characters glory::render)
add_library(glory::characters_client ALIAS glory_characters_client)

if(MSVC)
    target_compile_options(glory_characters PRIVATE /W4 /permissive-)
    target_compile_options(glory_characters_client PRIVATE /W4 /permissive-)
endif()
