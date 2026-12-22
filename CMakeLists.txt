cmake_minimum_required(VERSION 3.28)
project(DwcNative VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules here: without this, CMake 3.28 scans every source with clang-scan-deps (not installed).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

add_compile_options(-Wall -Wextra -Wno-unused-parameter)

if(EMSCRIPTEN)
  # The browser version: only the engine is built, never the game (preset `web`; docs/plano-web.md).
  set(YDIE_BUILD_RUNTIME ON)
  set(YDIE_BUILD_TESTS OFF)
  # The same engine wherever it is built, without the names of the builder's folders in it (assert's __FILE__).
  add_compile_options(-msimd128 -fwasm-exceptions "-ffile-prefix-map=${PROJECT_SOURCE_DIR}/=")
  add_link_options(-fwasm-exceptions)
  enable_testing()
  add_subdirectory(engine/ntr)
  add_subdirectory(src/game)
  add_subdirectory(web)
  return()
endif()

# Path to the user's own ROM: only the steps that generate code from it need it (M4 onwards). Never committed.
# Without it, rom/YDIE.nds is used when present; with neither, the game module and the tests that need it are skipped.
set(YDIE_ROM "" CACHE FILEPATH "Path to your own Digimon World Championship (USA) ROM dump")
if(NOT YDIE_ROM AND EXISTS ${PROJECT_SOURCE_DIR}/rom/YDIE.nds)
  set(YDIE_ROM ${PROJECT_SOURCE_DIR}/rom/YDIE.nds)
endif()
if(YDIE_ROM)
  get_filename_component(YDIE_ROM "${YDIE_ROM}" ABSOLUTE BASE_DIR ${PROJECT_SOURCE_DIR})
  message(STATUS "Game ROM: ${YDIE_ROM}")
endif()

option(YDIE_BUILD_TESTS "Build the tests" ON)
option(YDIE_BUILD_RUNTIME "Build the ntr runtime and melonDS core (needs the third_party/melonDS submodule)" ON)
option(YDIE_BUILD_REMAKE "Build the HD-2D remake's C++ (remake/; fetches godot-cpp)" OFF)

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

if(YDIE_BUILD_RUNTIME)
  add_subdirectory(src/game)
  add_subdirectory(src/app)
endif()

if(YDIE_BUILD_REMAKE)
  add_subdirectory(remake)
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
    # The runtime finds the function of the overlay that is in the shared slot (a made-up ROM).
    add_executable(test_runtime_overlays tests/test_runtime_overlays.cpp)
    target_link_libraries(test_runtime_overlays PRIVATE ntr_runtime)
    add_test(NAME runtime_overlays COMMAND test_runtime_overlays)
    # With the user's ROM: the port's ROM check, and the game recompiled from it (libydie_game.so).
    if(YDIE_ROM)
      add_executable(test_rom_check tests/test_rom_check.cpp)
      target_link_libraries(test_rom_check PRIVATE ydie_rom)
      add_test(NAME rom_check COMMAND test_rom_check "${YDIE_ROM}")
      add_executable(test_game_module tests/test_game_module.cpp)
      target_link_libraries(test_game_module PRIVATE ydie_host)
      add_dependencies(test_game_module ydie_game)
      add_test(NAME game_module COMMAND test_game_module $<TARGET_FILE:ydie_game>)
      # The clock the game reads: --rtc, a fixed one for tests, the PC's local time to play.
      find_program(YDIE_PYTHON3 python3)
      if(YDIE_PYTHON3)
        add_test(NAME dwc_native_clock
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_clock.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}")
        set_tests_properties(dwc_native_clock PROPERTIES TIMEOUT 120)
        # M7: save in the game, restart, continue; damaged saves.
        add_test(NAME dwc_native_save
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_save.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/tests/scenarios")
        set_tests_properties(dwc_native_save PROPERTIES TIMEOUT 300)
        # M7: the multiplayer menus with no network: an error message, no hang, no traffic.
        add_test(NAME dwc_native_offline
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_offline.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/tests/scenarios")
        set_tests_properties(dwc_native_offline PROPERTIES TIMEOUT 300)
        # --control: another program drives the game frame by frame (tools/player.py).
        add_test(NAME dwc_native_control
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_control.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}")
        set_tests_properties(dwc_native_control PROPERTIES TIMEOUT 120)
        # Past the tutorial: two days, the first title match, its medal and prize, and home again.
        add_test(NAME dwc_native_title
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_title.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/tests/scenarios")
        set_tests_properties(dwc_native_title PROPERTIES TIMEOUT 600)
      endif()
      # The whole port against the melonDS reference of M2 (golden/, made on this machine by tools/golden.sh):
      # the logos, the title screen after the intro video. Skipped without the reference.
      if(YDIE_PYTHON3 AND EXISTS "${PROJECT_SOURCE_DIR}/golden/hashes.txt")
        add_test(NAME dwc_native_golden
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_golden_frames.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/golden/hashes.txt" 240 420 2900)
        set_tests_properties(dwc_native_golden PROPERTIES TIMEOUT 300)
      endif()
      # M7: the music, its loudness, and the intro video's pictures and sound in step.
      if(YDIE_PYTHON3 AND EXISTS "${PROJECT_SOURCE_DIR}/golden/audio.wav")
        add_test(NAME dwc_native_audio
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/check_audio.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/golden"
                         "${PROJECT_SOURCE_DIR}/tests/scenarios/boot_to_hub.txt")
        set_tests_properties(dwc_native_audio PROPERTIES TIMEOUT 300)
      endif()
      # M6: the scripted route (boot, new game, farm tutorial, hunt, first battle) twice side by side: every frame's
      # hashes must match, the interpreter must never run (not even for the intro video's hand-written decoder), and the
      # overlays show it got there: hunt (0), base (18), match menu (10), battle (19), result (8).
      if(YDIE_PYTHON3)
        add_test(NAME dwc_native_replay
                 COMMAND "${YDIE_PYTHON3}" -I "${PROJECT_SOURCE_DIR}/tests/replay/check_replay.py"
                         $<TARGET_FILE:dwc-native> "${YDIE_ROM}" --frames 38400
                         --input "${PROJECT_SOURCE_DIR}/tests/scenarios/boot_to_hub.txt"
                         --input "${PROJECT_SOURCE_DIR}/tests/scenarios/hub_to_hunt.txt"
                         --input "${PROJECT_SOURCE_DIR}/tests/scenarios/hunt_to_battle.txt"
                         --expect-overlay 23300:0 --expect-overlay 28700:18 --expect-overlay 30000:10
                         --expect-overlay 33600:19 --expect-overlay 38390:8)
        set_tests_properties(dwc_native_replay PROPERTIES TIMEOUT 600)
      endif()
    endif()
    # The frontend's keyboard, mouse and scripted input (SDL's offscreen video driver: no window appears).
    add_executable(test_app_input tests/test_app_input.cpp)
    target_link_libraries(test_app_input PRIVATE dwc_app)
    add_test(NAME app_input COMMAND test_app_input)
    add_executable(test_app_clock tests/test_app_clock.cpp)
    target_link_libraries(test_app_clock PRIVATE dwc_app)
    add_test(NAME app_clock COMMAND test_app_clock)
    add_executable(test_app_save tests/test_app_save.cpp)
    target_link_libraries(test_app_save PRIVATE dwc_app)
    add_test(NAME app_save COMMAND test_app_save)
    add_executable(test_app_audio tests/test_app_audio.cpp)
    target_link_libraries(test_app_audio PRIVATE dwc_app)
    add_test(NAME app_audio COMMAND test_app_audio)
  endif()
endif()
