# 《墨渊》独立服务器：只编译 Classes/core、Classes/adventure 和
# Classes/net，不需要 Cocos2d-x 引擎。
#
#   cmake -S server -B build-server
#   cmake --build build-server --config Release
#
# 生成的程序叫 DeckbuilderServer（Windows 上在 build-server/Release 里）。
cmake_minimum_required(VERSION 3.10)
project(DeckbuilderServer CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SERVER_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/core/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/adventure/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/net/*.cc)

add_executable(DeckbuilderServer ${SERVER_SOURCES} main.cc)
target_include_directories(DeckbuilderServer PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes)

if(MSVC)
  # 源码统一 UTF-8，避免中文字符串乱码
  target_compile_options(DeckbuilderServer PRIVATE /utf-8 /W4)
else()
  target_compile_options(DeckbuilderServer PRIVATE -Wall -Wextra)
endif()

if(WIN32)
  # Winsock：联机模块的套接字实现需要
  target_link_libraries(DeckbuilderServer PRIVATE ws2_32)
else()
  # std::this_thread 在部分 Linux 工具链上需要显式链接线程库
  find_package(Threads REQUIRED)
  target_link_libraries(DeckbuilderServer PRIVATE Threads::Threads)
endif()
