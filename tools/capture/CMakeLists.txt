# ydie-capture: headless melonDS runner used for the M2 baseline (golden frames,
# frame hashes, scripted input, overlay-slot dumps). Links the melonDS core (GPL-3).
#
#   cmake -S tools/capture -B build/capture -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DMELONDS_SRC=$HOME/.local/src/melonDS
#   ninja -C build/capture
cmake_minimum_required(VERSION 3.24)
project(ydie_capture C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(MELONDS_SRC "$ENV{HOME}/.local/src/melonDS" CACHE PATH "melonDS source tree (pinned commit, see docs/plano-base.md)")

# Core only, interpreter only. GDBSTUB_ENABLED is set with add_definitions() inside
# melonDS, so it would not reach this directory and the NDS/ARM class layouts would
# differ between the core and this tool: keep the stub off here.
set(BUILD_QT_SDL OFF CACHE BOOL "" FORCE)
set(ENABLE_GDBSTUB OFF CACHE BOOL "" FORCE)
set(ENABLE_JIT OFF CACHE BOOL "" FORCE)
set(ENABLE_OGLRENDERER OFF CACHE BOOL "" FORCE)
set(ENABLE_LTO_RELEASE OFF CACHE BOOL "" FORCE)
add_subdirectory("${MELONDS_SRC}" melonDS EXCLUDE_FROM_ALL)

find_package(PNG REQUIRED)

add_executable(ydie-capture capture.cpp platform.cpp)
target_link_libraries(ydie-capture PRIVATE core PNG::PNG)
target_compile_options(ydie-capture PRIVATE -Wall -Wextra)
