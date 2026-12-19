cmake_minimum_required(VERSION 3.28)
project(lops_agent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# 统一编译选项：严格警告；Debug 带 sanitizer（见 LOPS_ENABLE_SANITIZERS）
add_compile_options(-Wall -Wextra -Wpedantic)

option(LOPS_ENABLE_SANITIZERS "Enable AddressSanitizer / UndefinedBehaviorSanitizer" OFF)
if(LOPS_ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

find_package(Threads REQUIRED)
find_package(yaml-cpp REQUIRED)
find_package(spdlog REQUIRED)
find_package(nlohmann_json REQUIRED)

# ---------------------------------------------------------------------------
# 核心静态库：核心循环、线程池、采集器、配置、工具；测试复用同一份代码
# ---------------------------------------------------------------------------
add_library(lops_agent_core STATIC
    src/app/Agent.cpp
    src/app/CliOptions.cpp
    src/collectors/CollectorRegistry.cpp
    src/collectors/CpuCollector.cpp
    src/collectors/DiskCollector.cpp
    src/collectors/LoadCollector.cpp
    src/collectors/MemoryCollector.cpp
    src/collectors/NetworkCollector.cpp
    src/collectors/ProcessCollector.cpp
    src/collectors/ProcReader.cpp
    src/config/Config.cpp
    src/core/EventLoop.cpp
    src/core/ThreadPool.cpp
    src/util/FileUtil.cpp
    src/util/Logger.cpp
    src/util/TimeUtil.cpp
)
target_include_directories(lops_agent_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(lops_agent_core PUBLIC
    Threads::Threads
    yaml-cpp
    spdlog::spdlog
    nlohmann_json::nlohmann_json
)

add_executable(lops-agent src/main.cpp)
target_link_libraries(lops-agent PRIVATE lops_agent_core)

enable_testing()
add_subdirectory(tests)
