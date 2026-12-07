add_library(glory_shared INTERFACE)
target_include_directories(glory_shared INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_library(glory::shared ALIAS glory_shared)

# 数值公式模块：属性转换、生命/法力、移速、冷却、治疗、减伤与伤害结算
add_library(glory_stats STATIC src/stats.cpp)
target_link_libraries(glory_stats PUBLIC glory::shared)
add_library(glory::stats ALIAS glory_stats)
