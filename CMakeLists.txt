cmake_minimum_required(VERSION 3.16)
project(PageForgeLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PAGEFORGE_BUILD_TESTS "Build the GoogleTest tests" ON)
option(PAGEFORGE_ASAN "Build with AddressSanitizer" OFF)

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# MinGW (e.g. VS Code on Windows): link the C++ runtime into the programs, so
# they do not load a different libstdc++ DLL (such as Git Bash's) and crash.
if(MINGW)
  add_link_options(-static)
endif()

if(PAGEFORGE_ASAN)
  if(MSVC)
    add_compile_options(/fsanitize=address)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address)
  endif()
endif()

# ---- Core library: policies, buffer pool, readers, indexes ----
add_library(pageforge_core
  src/arc_policy.cpp
  src/bplus_tree.cpp
  src/buffer_pool.cpp
  src/clock_policy.cpp
  src/extendible_hash.cpp
  src/index.cpp
  src/index_runner.cpp
  src/lru2_policy.cpp
  src/lru_policy.cpp
  src/ops_reader.cpp
  src/page_tracker.cpp
  src/policy_factory.cpp
  src/trace_reader.cpp
)
target_include_directories(pageforge_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# ---- Programs ----
add_executable(sim apps/sim_main.cpp)
target_link_libraries(sim PRIVATE pageforge_core)

add_executable(index_sim apps/index_sim_main.cpp)
target_link_libraries(index_sim PRIVATE pageforge_core)

# Analysis tool for the report: lookup misses per B+tree level / hash step.
add_executable(level_misses apps/level_misses_main.cpp)
target_link_libraries(level_misses PRIVATE pageforge_core)

# ---- Tests ----
if(PAGEFORGE_BUILD_TESTS)
  enable_testing()

  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
      googletest
      URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
  endif()

  add_executable(pageforge_tests
    tests/trace_reader_test.cpp
    tests/lru_policy_test.cpp
    tests/clock_policy_test.cpp
    tests/lru2_policy_test.cpp
    tests/arc_policy_test.cpp
    tests/buffer_pool_test.cpp
    tests/ops_reader_test.cpp
    tests/extendible_hash_test.cpp
    tests/bplus_tree_test.cpp
  )
  target_link_libraries(pageforge_tests PRIVATE pageforge_core GTest::gtest_main)
  target_compile_definitions(pageforge_tests PRIVATE
    PAGEFORGE_TRACES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/traces"
    PAGEFORGE_EXPECTED_DIR="${CMAKE_CURRENT_SOURCE_DIR}/expected")

  include(GoogleTest)
  gtest_discover_tests(pageforge_tests)
endif()
