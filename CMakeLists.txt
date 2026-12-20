cmake_minimum_required(VERSION 3.28)
project(DwcNative VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules here: without this, CMake 3.28 scans every source with clang-scan-deps (not installed).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_compile_options(-Wall -Wextra -Wno-unused-parameter)

# Path to the user's own ROM: only the steps that generate code from it need it (M4 onwards). Never committed.
set(YDIE_ROM "" CACHE FILEPATH "Path to your own Digimon World Championship (USA) ROM dump")

option(YDIE_BUILD_TESTS "Build the tests" ON)
option(YDIE_BUILD_RUNTIME "Build the ntr runtime and melonDS core (needs the third_party/melonDS submodule)" ON)

if(YDIE_BUILD_TESTS)
  enable_testing()  # before any add_subdirectory that registers tests
endif()

add_subdirectory(engine/ntr)

if(YDIE_BUILD_RUNTIME)
  # SDL3 (zlib licence): window, input and audio for the frontend (src/app, M5). Fetched into the build directory.
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
  target_compile_options(SDL3-static PRIVATE -w)  # third-party code: not our warnings
endif()

if(YDIE_BUILD_TESTS)
  # The SDL3 build must have a video and an audio backend on this machine (checked without opening a window).
  if(YDIE_BUILD_RUNTIME)
    add_executable(test_sdl_backends tests/test_sdl_backends.cpp)
    target_link_libraries(test_sdl_backends PRIVATE SDL3::SDL3-static)
    add_test(NAME sdl_backends COMMAND test_sdl_backends)
    # The runtime and the melonDS core link into a program (no ROM: it only checks that every symbol resolves).
    add_executable(test_runtime_link tests/test_runtime_link.cpp)
    target_link_libraries(test_runtime_link PRIVATE ntr_runtime)
    add_test(NAME runtime_link COMMAND test_runtime_link)
  endif()
endif()
