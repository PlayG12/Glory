# 本地依赖路径：开发阶段完全离线，仅从 D:/Libraries 取依赖
set(GLORY_LIBS_ROOT "D:/Libraries" CACHE PATH "第三方依赖根目录")
set(GLORY_SDL3_DIR "${GLORY_LIBS_ROOT}/SDL3-temp/SDL3-3.4.12" CACHE PATH "SDL3 预编译包目录")
set(GLORY_ENET_SOURCE_DIR "${GLORY_LIBS_ROOT}/enet-temp/enet-master" CACHE PATH "ENet 源码目录")
set(GLORY_STB_DIR "${GLORY_LIBS_ROOT}/stb" CACHE PATH "stb 头文件目录")

if(NOT EXISTS "${GLORY_SDL3_DIR}/cmake/SDL3Config.cmake")
    message(FATAL_ERROR "未找到 SDL3：${GLORY_SDL3_DIR}，请检查 GLORY_SDL3_DIR")
endif()

if(NOT EXISTS "${GLORY_ENET_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "未找到 ENet 源码：${GLORY_ENET_SOURCE_DIR}，请检查 GLORY_ENET_SOURCE_DIR")
endif()

if(NOT EXISTS "${GLORY_STB_DIR}/stb_truetype.h")
    message(FATAL_ERROR "未找到 stb_truetype.h：${GLORY_STB_DIR}，请检查 GLORY_STB_DIR")
endif()

# CMake 4 移除了对旧版策略的兼容，第三方配置脚本需要显式放宽
if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "兼容旧版 CMake 策略" FORCE)
endif()

find_package(SDL3 CONFIG REQUIRED PATHS "${GLORY_SDL3_DIR}/cmake")

# ENet 采用单头文件仓库，直接以源码子目录方式编译为静态库
set(ENET_STATIC ON CACHE BOOL "" FORCE)
set(ENET_SHARED OFF CACHE BOOL "" FORCE)
set(ENET_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${GLORY_ENET_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/enet" EXCLUDE_FROM_ALL)
