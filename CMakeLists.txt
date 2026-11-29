cmake_minimum_required(VERSION 3.16)
project(fake-hp-run LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

# 优先使用系统已安装的 ftxui，找不到时自动拉取源码构建
find_package(ftxui 5 CONFIG QUIET)
if(NOT ftxui_FOUND)
  include(FetchContent)
  FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG        v5.0.0
    GIT_SHALLOW    TRUE
  )
  set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(ftxui)
endif()

add_executable(fake-hp-run
  src/main.cpp
  src/config.cpp
  src/format.cpp
  src/ui.cpp
)

target_link_libraries(fake-hp-run PRIVATE
  ftxui::component
  ftxui::dom
  ftxui::screen
  Threads::Threads
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(fake-hp-run PRIVATE -Wall -Wextra)
endif()
