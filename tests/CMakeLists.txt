# 战斗核心、冒险流程和联机模块的单元测试：只编译 Classes/core、
# Classes/adventure 和 Classes/net，不需要 Cocos2d-x 引擎。
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests --config Debug
#   ctest --test-dir build-tests -C Debug --output-on-failure
cmake_minimum_required(VERSION 3.10)
project(DeckbuilderCoreTests CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# core 是战斗规则，adventure 是冒险流程，net 是联机模块；三者都不依赖引擎。
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/core/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/adventure/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes/net/*.cc)
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/core/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/adventure/*.cc
  ${CMAKE_CURRENT_SOURCE_DIR}/net/*.cc)

# 被测的源码只编译一遍，测试程序和模拟工具共用。
add_library(core_objects OBJECT ${CORE_SOURCES})
target_include_directories(core_objects PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes)

add_executable(core_tests $<TARGET_OBJECTS:core_objects> ${TEST_SOURCES}
  test_main.cc)
target_include_directories(core_tests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes
  ${CMAKE_CURRENT_SOURCE_DIR})

# 「成字」玩法的数值模拟：固定种子打几百场战斗，打印成字率。
# 不是测试，不会被 ctest 运行；用法见 sim/glyph_sim.cc 开头。
add_executable(glyph_sim $<TARGET_OBJECTS:core_objects> sim/glyph_sim.cc)
target_include_directories(glyph_sim PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../Classes)

add_executable(campaign_sim $<TARGET_OBJECTS:core_objects> sim/campaign_sim.cc)
target_include_directories(campaign_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Classes)

foreach(target core_objects core_tests glyph_sim campaign_sim)
  if(MSVC)
    # 源码统一 UTF-8，避免中文字符串乱码
    target_compile_options(${target} PRIVATE /utf-8 /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
endforeach()

if(WIN32)
  # Winsock：联机模块的套接字实现需要
  target_link_libraries(core_tests PRIVATE ws2_32)
  target_link_libraries(glyph_sim PRIVATE ws2_32)
  target_link_libraries(campaign_sim PRIVATE ws2_32)
endif()

enable_testing()
add_test(NAME core_tests COMMAND core_tests)
