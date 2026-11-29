cmake_minimum_required(VERSION 3.16)
project(fake-hp-run LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

# 兼容 ftxui 5 / 6 / 7：
# 优先使用系统已安装的 ftxui（>= 5），找不到时拉取源码构建。
# 需要指定版本时：-DFTXUI_FETCH_TAG=v6.1.9
set(FTXUI_FETCH_TAG "v7.0.3" CACHE STRING "FTXUI git tag used when no system package is found")

# 注意：FTXUI 的 config-version 用的是 SameMajorVersion，
# 写成 find_package(ftxui 5) 会拒绝 6.x/7.x，所以这里不带版本查找再手动判断。
find_package(ftxui CONFIG QUIET)

if(ftxui_FOUND AND ftxui_VERSION AND ftxui_VERSION VERSION_LESS 5)
  message(STATUS "Found ftxui ${ftxui_VERSION} (< 5), will fetch ${FTXUI_FETCH_TAG}")
  set(ftxui_FOUND FALSE)
endif()

if(ftxui_FOUND)
  message(STATUS "Using system ftxui ${ftxui_VERSION} (${ftxui_DIR})")
else()
  include(FetchContent)
  FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG        ${FTXUI_FETCH_TAG}
    GIT_SHALLOW    TRUE
  )
  set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(ftxui)
  message(STATUS "Using fetched ftxui ${FTXUI_FETCH_TAG}")
endif()

add_executable(fake-hp-run
  src/main.cpp
  src/config.cpp
  src/format.cpp
  src/ui.cpp
)

# v5/v6/v7 都提供 component/dom/screen 三个目标；
# 若某个发行版只提供总目标，则回退到 ftxui::ftxui。
if(TARGET ftxui::component)
  set(FTXUI_LIBS ftxui::component ftxui::dom ftxui::screen)
else()
  set(FTXUI_LIBS ftxui::ftxui)
endif()

target_link_libraries(fake-hp-run PRIVATE
  ${FTXUI_LIBS}
  Threads::Threads
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(fake-hp-run PRIVATE -Wall -Wextra)
endif()
