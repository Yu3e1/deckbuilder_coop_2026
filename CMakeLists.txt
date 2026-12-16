# 基于 Cocos2d-x 4.0 cpp 模板改写。
# 引擎需放在仓库根目录的 cocos2d/ 下（不入库），见 README。
cmake_minimum_required(VERSION 3.10)

set(APP_NAME DeckbuilderCoop)
project(${APP_NAME})

set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
if(NOT EXISTS ${COCOS2DX_ROOT_PATH}/cocos)
  message(FATAL_ERROR
    "找不到 Cocos2d-x 引擎：请把 Cocos2d-x 4.0 解压到 ${COCOS2DX_ROOT_PATH}")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # 引擎 4.0 的一些源文件用了 uint32_t、memcpy、std::function 等却没有包含
  # 对应的头文件，旧编译器碰巧能编过，GCC 13 起会报错。这里让编译器替每个
  # 源文件先包含这几个标准头文件；对本来就包含了的文件没有影响。
  string(APPEND CMAKE_CXX_FLAGS
    " -include cstdint -include cstring -include memory -include string"
    " -include functional -include limits")
endif()

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${COCOS2DX_ROOT_PATH}/cmake/Modules/)
include(CocosBuildSet)
add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)

# ---- 资源 ----
set(GAME_RES_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/Resources")
if(APPLE OR WINDOWS)
  cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

# ---- 源码：Classes/ 下的 .h/.cc 自动收集 ----
# 新增文件后需要重新运行一次 cmake。
file(GLOB_RECURSE GAME_HEADER CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.h)
file(GLOB_RECURSE GAME_SOURCE CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.cc)

if(LINUX)
  # libm_compat.cc：引擎预编译库需要的数学函数别名，说明见文件开头。
  list(APPEND GAME_SOURCE proj.linux/main.cc proj.linux/libm_compat.cc)
elseif(WINDOWS)
  list(APPEND GAME_HEADER proj.win32/main.h)
  list(APPEND GAME_SOURCE proj.win32/main.cc ${common_res_files})
endif()

set(all_code_files ${GAME_HEADER} ${GAME_SOURCE})
add_executable(${APP_NAME} ${all_code_files})
# 引擎默认使用 C++11，游戏与测试、服务器统一使用 C++14。
set_target_properties(${APP_NAME} PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON)

target_link_libraries(${APP_NAME} cocos2d)
target_include_directories(${APP_NAME}
  PRIVATE Classes
  PRIVATE third_party
  PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/)

if(WINDOWS)
  # Winsock：Classes/net 的套接字实现需要
  target_link_libraries(${APP_NAME} ws2_32)
endif()

if(MSVC)
  # 源码统一 UTF-8，避免中文字符串乱码
  target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()

setup_cocos_app_config(${APP_NAME})

if(WINDOWS)
  cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
  cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
  cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()
