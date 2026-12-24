# 基于 Cocos2d-x 4.0 cpp 模板改写。
# 引擎需放在仓库根目录的 cocos2d/ 下（不入库），见 README。
cmake_minimum_required(VERSION 3.10)

set(APP_NAME DeckbuilderCoop)
project(${APP_NAME})

set(COCOS2DX_ROOT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cocos2d" CACHE PATH "Cocos2d-x 4.0")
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

# 卡牌、手牌布局和笔触动画都不依赖物理模拟。Windows 预编译包未带
# Chipmunk、Bullet 的调试符号，同时关闭外部库与引擎中的对应接口。
if(MSVC AND WIN32)
  set(BUILD_EXT_CHIPMUNK OFF CACHE BOOL "Build Cocos with Chipmunk" FORCE)
  set(BUILD_EXT_BULLET OFF CACHE BOOL "Build Cocos with Bullet" FORCE)
endif()
add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
include(cmake/LabelAtlas.cmake)
if(MSVC AND WIN32)
  target_compile_definitions(cocos2d PUBLIC CC_USE_PHYSICS=0 CC_USE_3D_PHYSICS=0)
endif()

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
elseif(ANDROID)
  # 安卓端没有 main()：引擎加载 .so 后调用这里的 cocos_android_app_init。
  list(APPEND GAME_SOURCE proj.android/app/jni/main.cc)
endif()

set(all_code_files ${GAME_HEADER} ${GAME_SOURCE})

if(ANDROID)
  # 安卓上编译成共享库，库名必须和 AndroidManifest.xml 里的 lib_name 一致。
  add_library(${APP_NAME} SHARED ${all_code_files})
  add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android
                   ${ENGINE_BINARY_PATH}/cocos/platform)
  target_link_libraries(${APP_NAME}
    -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
else()
  add_executable(${APP_NAME} ${all_code_files})
endif()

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

# 引擎先写入 /SUBSYSTEM:WINDOWS，再追加客户端的链接选项。
setup_cocos_app_config(${APP_NAME})

if(MSVC)
  # 源码统一 UTF-8，避免中文字符串乱码
  target_compile_options(${APP_NAME} PRIVATE /utf-8)

  # Win32 客户端与引擎使用动态运行库（Release /MD，Debug /MDd）。
  # Cocos2d-x 4.0 自带的 JPEG、WebP 和 FreeType 静态库还请求 LIBCMT。
  # 只在客户端排除冲突的默认库，Debug 也不引入预编译库请求的发布版 CRT。
  if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set_property(TARGET ${APP_NAME} APPEND_STRING PROPERTY LINK_FLAGS
                 " /NODEFAULTLIB:LIBCMT")
    set_property(TARGET ${APP_NAME} APPEND_STRING PROPERTY LINK_FLAGS_DEBUG
                 " /NODEFAULTLIB:MSVCRT")
  endif()
endif()

if(WINDOWS)
  cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
  cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
  cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()
