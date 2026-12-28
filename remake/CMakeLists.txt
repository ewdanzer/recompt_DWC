# The HD-2D remake's C++ (docs/plano-remake-hd2d.md): the Godot extension and its tests.
# The Godot editor comes from tools/setup_godot.sh (build/godot/godot) or DWC_GODOT; without it the Godot tests are
# not registered.

set(DWC_GODOT "$ENV{GODOT}" CACHE FILEPATH "Godot 4.8 editor binary (default: build/godot/godot)")
if(NOT DWC_GODOT AND EXISTS "${PROJECT_SOURCE_DIR}/build/godot/godot")
  set(DWC_GODOT "${PROJECT_SOURCE_DIR}/build/godot/godot")
endif()
set(DWC_REMAKE_PROJECT "${CMAKE_CURRENT_SOURCE_DIR}/game")

# godot-cpp (MIT): the C++ bindings for Godot's extension interface, for the API of Godot 4.8.
include(FetchContent)
set(GODOTCPP_API_VERSION 4.8 CACHE STRING "" FORCE)
if(CMAKE_BUILD_TYPE STREQUAL "Release")  # the packaged game (tools/package_remake.sh)
  set(GODOTCPP_TARGET template_release CACHE STRING "" FORCE)
else()
  set(GODOTCPP_TARGET template_debug CACHE STRING "" FORCE)
endif()
# Our code uses the standard library, which reports errors by exception (std::filesystem, std::thread).
set(GODOTCPP_DISABLE_EXCEPTIONS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(godot-cpp
  GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
  GIT_TAG 10.0.1-stable
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(godot-cpp)
target_compile_options(godot-cpp PRIVATE -w)  # third-party code: not our warnings

# The extension: libdwc_remake.so, copied into the Godot project (remake/game/bin/, git-ignored) after each build.
add_library(dwc_remake SHARED
  gdext/register_types.cpp
  gdext/remake_info.cpp
  gdext/oracle_bridge.cpp
  gdext/farm_core.cpp
  gdext/battle_core.cpp
  gdext/hunt_core.cpp
  gdext/pack_reader.cpp)
target_link_libraries(dwc_remake PRIVATE godot::cpp remake_oracle remake_core)
set_target_properties(dwc_remake PROPERTIES CXX_VISIBILITY_PRESET hidden)
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")  # the package has a project folder of its own
add_custom_command(TARGET dwc_remake POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${DWC_REMAKE_PROJECT}/bin"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:dwc_remake> "${DWC_REMAKE_PROJECT}/bin/"
  VERBATIM)
endif()

# The oracle side (no Godot): reads the recompiled game's state for the slice (docs/plano-remake-hd2d.md, M1).
find_package(Threads REQUIRED)
add_library(remake_oracle STATIC
  oracle/farm_snapshot.cpp
  oracle/control_process.cpp
  oracle/oracle_client.cpp
  oracle/oracle_session.cpp)
target_include_directories(remake_oracle PUBLIC oracle)
target_link_libraries(remake_oracle PUBLIC Threads::Threads)
set_target_properties(remake_oracle PROPERTIES POSITION_INDEPENDENT_CODE ON)  # linked into the Godot extension

# The rules of the remake (docs/plano-remake-hd2d.md, section 4): plain C++, no Godot, no clock, no randomness of
# the system. Linked into the Godot extension.
# remake/data/ (schemas, the remake layer) compiled in: remake::core::data_file (core/data_files.hpp).
file(GLOB_RECURSE REMAKE_DATA_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/*.json")
set(REMAKE_DATA_CPP "${CMAKE_CURRENT_BINARY_DIR}/generated/remake_data.cpp")
add_custom_command(OUTPUT "${REMAKE_DATA_CPP}"
  COMMAND "${CMAKE_COMMAND}" "-DBASE=${CMAKE_CURRENT_SOURCE_DIR}/data" "-DOUT=${REMAKE_DATA_CPP}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/data/embed_data.cmake"
  DEPENDS ${REMAKE_DATA_FILES} "${CMAKE_CURRENT_SOURCE_DIR}/data/embed_data.cmake"
  COMMENT "Compiling in remake/data"
  VERBATIM)
add_library(remake_core STATIC
  core/calendar.cpp
  core/commands.cpp
  core/care.cpp
  core/health.cpp
  core/cages.cpp
  core/farm.cpp
  core/json.cpp
  core/growth_data.cpp
  core/battle_data.cpp
  core/damage.cpp
  core/battle.cpp
  core/record.cpp
  core/titles.cpp
  core/practice.cpp
  core/team_code.cpp
  core/events.cpp
  core/hunt_data.cpp
  core/hunt.cpp
  core/shop.cpp
  core/mail.cpp
  core/training.cpp
  core/evolution.cpp
  core/personality.cpp
  core/routine.cpp
  core/fusion.cpp
  core/guide.cpp
  core/schema.cpp
  core/species.cpp
  core/farm_json.cpp
  core/save.cpp
  core/pack.cpp
  "${REMAKE_DATA_CPP}")
target_include_directories(remake_core PUBLIC core)
set_target_properties(remake_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(YDIE_BUILD_TESTS)
  add_executable(test_calendar core/tests/test_calendar.cpp)
  target_link_libraries(test_calendar PRIVATE remake_core)
  add_test(NAME remake_core_calendar COMMAND test_calendar)
  add_executable(test_care core/tests/test_care.cpp)
  target_link_libraries(test_care PRIVATE remake_core)
  add_test(NAME remake_core_care COMMAND test_care)
  add_executable(test_health core/tests/test_health.cpp)
  target_link_libraries(test_health PRIVATE remake_core)
  add_test(NAME remake_core_health COMMAND test_health)
  add_executable(test_json core/tests/test_json.cpp)
  target_link_libraries(test_json PRIVATE remake_core)
  add_test(NAME remake_core_json COMMAND test_json)
  add_executable(test_schema core/tests/test_schema.cpp)
  target_link_libraries(test_schema PRIVATE remake_core)
  add_test(NAME remake_core_schema COMMAND test_schema)
  add_executable(test_species core/tests/test_species.cpp)
  target_link_libraries(test_species PRIVATE remake_core)
  add_test(NAME remake_core_species COMMAND test_species)
  add_executable(test_growth_data core/tests/test_growth_data.cpp)
  target_link_libraries(test_growth_data PRIVATE remake_core)
  add_test(NAME remake_core_growth_data COMMAND test_growth_data)
  add_executable(test_battle_data core/tests/test_battle_data.cpp)
  target_link_libraries(test_battle_data PRIVATE remake_core)
  add_test(NAME remake_core_battle_data COMMAND test_battle_data)
  add_executable(test_damage core/tests/test_damage.cpp)
  target_link_libraries(test_damage PRIVATE remake_core)
  add_test(NAME remake_core_damage COMMAND test_damage)
  add_executable(test_battle core/tests/test_battle.cpp)
  target_link_libraries(test_battle PRIVATE remake_core)
  add_test(NAME remake_core_battle COMMAND test_battle)
  add_executable(test_orders core/tests/test_orders.cpp)
  target_link_libraries(test_orders PRIVATE remake_core)
  add_test(NAME remake_core_orders COMMAND test_orders)
  add_executable(test_record core/tests/test_record.cpp)
  target_link_libraries(test_record PRIVATE remake_core)
  add_test(NAME remake_core_record COMMAND test_record)
  add_executable(test_titles core/tests/test_titles.cpp)
  target_link_libraries(test_titles PRIVATE remake_core)
  add_test(NAME remake_core_titles COMMAND test_titles)
  add_executable(test_team_code core/tests/test_team_code.cpp)
  target_link_libraries(test_team_code PRIVATE remake_core)
  add_test(NAME remake_core_team_code COMMAND test_team_code)
  add_executable(test_practice core/tests/test_practice.cpp)
  target_link_libraries(test_practice PRIVATE remake_core)
  add_test(NAME remake_core_practice COMMAND test_practice)
  add_executable(test_events core/tests/test_events.cpp)
  target_link_libraries(test_events PRIVATE remake_core)
  add_test(NAME remake_core_events COMMAND test_events)
  add_executable(test_cages core/tests/test_cages.cpp)
  target_link_libraries(test_cages PRIVATE remake_core)
  add_test(NAME remake_core_cages COMMAND test_cages)
  add_executable(test_shop core/tests/test_shop.cpp)
  target_link_libraries(test_shop PRIVATE remake_core)
  add_test(NAME remake_core_shop COMMAND test_shop)
  add_executable(test_mail core/tests/test_mail.cpp)
  target_link_libraries(test_mail PRIVATE remake_core)
  add_test(NAME remake_core_mail COMMAND test_mail)
  add_executable(test_hunt core/tests/test_hunt.cpp)
  target_link_libraries(test_hunt PRIVATE remake_core)
  add_test(NAME remake_core_hunt COMMAND test_hunt)
  add_executable(test_recovery core/tests/test_recovery.cpp)
  target_link_libraries(test_recovery PRIVATE remake_core)
  add_test(NAME remake_core_recovery COMMAND test_recovery)
  add_executable(test_training core/tests/test_training.cpp)
  target_link_libraries(test_training PRIVATE remake_core)
  add_test(NAME remake_core_training COMMAND test_training)
  add_executable(test_personality core/tests/test_personality.cpp)
  target_link_libraries(test_personality PRIVATE remake_core)
  add_test(NAME remake_core_personality COMMAND test_personality)
  add_executable(test_routine core/tests/test_routine.cpp)
  target_link_libraries(test_routine PRIVATE remake_core)
  add_test(NAME remake_core_routine COMMAND test_routine)
  add_executable(test_fusion core/tests/test_fusion.cpp)
  target_link_libraries(test_fusion PRIVATE remake_core)
  add_test(NAME remake_core_fusion COMMAND test_fusion)
  add_executable(test_evolution core/tests/test_evolution.cpp)
  target_link_libraries(test_evolution PRIVATE remake_core)
  add_test(NAME remake_core_evolution COMMAND test_evolution)
  add_executable(test_guide core/tests/test_guide.cpp)
  target_link_libraries(test_guide PRIVATE remake_core)
  add_test(NAME remake_core_guide COMMAND test_guide)
  add_executable(test_farm_json core/tests/test_farm_json.cpp)
  target_link_libraries(test_farm_json PRIVATE remake_core)
  add_test(NAME remake_core_farm_json COMMAND test_farm_json)
  add_executable(test_save core/tests/test_save.cpp)
  target_link_libraries(test_save PRIVATE remake_core)
  add_test(NAME remake_core_save COMMAND test_save)
  add_executable(test_pack core/tests/test_pack.cpp)
  target_link_libraries(test_pack PRIVATE remake_core)
  add_test(NAME remake_core_pack COMMAND test_pack)
  add_executable(test_commands core/tests/test_commands.cpp)
  target_link_libraries(test_commands PRIVATE remake_core)
  add_test(NAME remake_core_commands COMMAND test_commands)
  find_program(DWC_PYTHON3 python3)
  add_test(NAME remake_core_determinism
           COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/core/tests/no_system_clock.py"
                   "${CMAKE_CURRENT_SOURCE_DIR}/core")
  add_executable(test_core_oracle core/tests/test_core_oracle.cpp)
  target_link_libraries(test_core_oracle PRIVATE remake_core remake_oracle)
  add_executable(care_day_oracle core/tests/care_day_oracle.cpp)
  target_link_libraries(care_day_oracle PRIVATE remake_core remake_oracle)
  add_executable(growth_oracle core/tests/growth_oracle.cpp)
  target_link_libraries(growth_oracle PRIVATE remake_core remake_oracle)
  add_executable(battle_oracle core/tests/battle_oracle.cpp)
  target_link_libraries(battle_oracle PRIVATE remake_core)
  add_executable(shop_oracle core/tests/shop_oracle.cpp)
  target_link_libraries(shop_oracle PRIVATE remake_core)
  add_executable(battle_stats core/tests/battle_stats.cpp)
  target_link_libraries(battle_stats PRIVATE remake_core)
  # A report for docs/notes/batalha.md, not a test (docs/plano-remake-batalha.md, task 19).
  add_executable(battle_report core/tests/battle_report.cpp)
  target_link_libraries(battle_report PRIVATE remake_core)
  add_executable(recovery_oracle core/tests/recovery_oracle.cpp)
  target_link_libraries(recovery_oracle PRIVATE remake_core remake_oracle)
  add_executable(remake-care-replay core/tests/care_replay.cpp)
  target_link_libraries(remake-care-replay PRIVATE remake_core)
  add_executable(test_farm_snapshot oracle/tests/test_farm_snapshot.cpp)
  target_link_libraries(test_farm_snapshot PRIVATE remake_oracle)
  add_test(NAME remake_farm_snapshot COMMAND test_farm_snapshot)
  add_executable(test_oracle_client oracle/tests/test_oracle_client.cpp)
  target_link_libraries(test_oracle_client PRIVATE remake_oracle)
  add_test(NAME remake_oracle_client COMMAND test_oracle_client)
  add_executable(test_oracle_session oracle/tests/test_oracle_session.cpp)
  target_link_libraries(test_oracle_session PRIVATE remake_oracle)
  add_test(NAME remake_oracle_session COMMAND test_oracle_session)
  if(YDIE_ROM AND YDIE_BUILD_RUNTIME)
    # The slice's save, made once by the recompiled game (remake/tools/make_slice_save.sh), under build/.
    set(DWC_SLICE_SAVE "${CMAKE_BINARY_DIR}/remake/slice.sav")
    add_test(NAME remake_slice_save
             COMMAND sh -c "[ -s \"$2\" ] || bash \"$0\" \"$1\" \"$3\" \"$2\""
                     "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_slice_save.sh" $<TARGET_FILE:dwc-native>
                     "${DWC_SLICE_SAVE}" "${YDIE_ROM}")
    set_tests_properties(remake_slice_save PROPERTIES FIXTURES_SETUP remake_slice_save TIMEOUT 120)
    add_test(NAME remake_farm_snapshot_oracle
             COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/oracle/tests/farm_oracle.sh" $<TARGET_FILE:dwc-native>
                     "${YDIE_ROM}" "${DWC_SLICE_SAVE}" $<TARGET_FILE:test_farm_snapshot>
                     "${CMAKE_BINARY_DIR}/remake/farm-oracle")
    set_tests_properties(remake_farm_snapshot_oracle PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 120
                         SKIP_RETURN_CODE 77)
    # It kills dwc-native on purpose: run it in a process namespace of its own, so that no mistake can signal the
    # user's other processes (unshare from util-linux; without it, the test runs as is).
    find_program(DWC_UNSHARE unshare)
    set(DWC_ISOLATED)
    if(DWC_UNSHARE)
      set(DWC_ISOLATED "${DWC_UNSHARE}" --user --map-root-user --pid --fork --kill-child)
    endif()
    add_test(NAME remake_oracle_client_live
             COMMAND ${DWC_ISOLATED} $<TARGET_FILE:test_oracle_client> $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${DWC_SLICE_SAVE}"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt")
    set_tests_properties(remake_oracle_client_live PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 120
                         SKIP_RETURN_CODE 77)
    add_test(NAME remake_oracle_session_live
             COMMAND ${DWC_ISOLATED} $<TARGET_FILE:test_oracle_session> $<TARGET_FILE:dwc-native> "${YDIE_ROM}"
                     "${DWC_SLICE_SAVE}" "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt")
    set_tests_properties(remake_oracle_session_live PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 120
                         SKIP_RETURN_CODE 77)
    # The core against the recompiled game: the same state, the same played minutes, the same result.
    add_test(NAME remake_core_oracle
             COMMAND $<TARGET_FILE:test_core_oracle> $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${DWC_SLICE_SAVE}"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt")
    set_tests_properties(remake_core_oracle PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 600
                         SKIP_RETURN_CODE 77)
    # A day of care in both, block by block (docs/plano-remake-cuidado.md, task 8).
    add_test(NAME remake_care_day
             COMMAND $<TARGET_FILE:care_day_oracle> $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${DWC_SLICE_SAVE}"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt")
    set_tests_properties(remake_care_day PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 600
                         SKIP_RETURN_CODE 77)
    # Evolution in both: four cases from the slice, through the night (docs/plano-remake-ciclo-treino.md, task 9).
    add_test(NAME remake_growth_oracle
             COMMAND $<TARGET_FILE:growth_oracle> $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${DWC_SLICE_SAVE}"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt"
                     "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_growth_oracle PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 1800 LABELS long SKIP_RETURN_CODE 77)
    # The core's damage against the original's, call by call, in six battles of the route with values written into
    # them (docs/plano-remake-batalha.md, task 14): melonDS with its GDB stub, about 6 minutes.
    add_test(NAME remake_battle_hits
             COMMAND sh -c "\"$0\" -I \"$1\" hits --suite --rom \"$2\" && \"$3\" hits $4/hits_base.jsonl $4/hits_levels.jsonl $4/hits_defense_top.jsonl $4/hits_field.jsonl $4/hits_adjust.jsonl $4/hits_buffs.jsonl --base \"$5\""
                     ${DWC_PYTHON3} "${CMAKE_CURRENT_SOURCE_DIR}/tools/battle_probe.py" "${YDIE_ROM}"
                     $<TARGET_FILE:battle_oracle> "${PROJECT_SOURCE_DIR}/build/battle"
                     "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_battle_hits PROPERTIES FIXTURES_REQUIRED remake_base_layer TIMEOUT 1800
                         LABELS long SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
    # The rewards in both: a free battle and the Ace of Spring on the port, then the same end through the core.
    add_test(NAME remake_battle_rewards
             COMMAND sh -c "\"$0\" -I \"$1\" rewards --native \"$2\" --rom \"$3\" --save \"$4\" --out \"$5\" && \"$6\" rewards \"$5\" --base \"$7\""
                     ${DWC_PYTHON3} "${CMAKE_CURRENT_SOURCE_DIR}/tools/battle_probe.py" $<TARGET_FILE:dwc-native>
                     "${YDIE_ROM}" "${DWC_SLICE_SAVE}" "${PROJECT_SOURCE_DIR}/build/battle/rewards.json"
                     $<TARGET_FILE:battle_oracle> "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_battle_rewards PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 900 LABELS long SKIP_RETURN_CODE 77)
    # The remake's fusions name species of the ROM (docs/desenho-remake-fusao.md).
    add_test(NAME remake_fusions_data
             COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/fusions_data.py"
                     "${CMAKE_CURRENT_SOURCE_DIR}/data/remake/fusions.json"
                     "${CMAKE_BINARY_DIR}/remake/extract-test/a/data/species.json")
    set_tests_properties(remake_fusions_data PROPERTIES FIXTURES_REQUIRED remake_base_layer TIMEOUT 30)
    # The original's shop on the port against the core on the same ROM's layer (docs/plano-remake-loja.md, task 9).
    add_test(NAME remake_shop_facts
             COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/shop_probe.py"
                     --native $<TARGET_FILE:dwc-native> --rom "${YDIE_ROM}" --save "${DWC_SLICE_SAVE}"
                     --oracle $<TARGET_FILE:shop_oracle>
                     --layer "${CMAKE_BINARY_DIR}/remake/extract-test/a/data/shop.json")
    set_tests_properties(remake_shop_facts PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 300 SKIP_RETURN_CODE 77)
    # The qualifiers' round 0 on the port and the screen between the rounds: the recovery, the bond, the round and
    # the teams drawn (docs/plano-remake-campeonato.md, task 9).
    add_test(NAME remake_battle_event
             COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/battle_probe.py" event
                     --native $<TARGET_FILE:dwc-native> --rom "${YDIE_ROM}" --save "${DWC_SLICE_SAVE}"
                     --out "${PROJECT_SOURCE_DIR}/build/battle/event.json")
    set_tests_properties(remake_battle_event PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 900 LABELS long SKIP_RETURN_CODE 77
                         PASS_REGULAR_EXPRESSION "event: all checks passed")
    # The core's battles against the original's, in statistics: six match-ups, 20 battles each on the port (three at a
    # time, about 11 minutes) and 200 in the core (docs/plano-remake-batalha.md, task 15).
    add_test(NAME remake_battle_stats
             COMMAND sh -c "\"$0\" -I \"$1\" --native \"$2\" --rom \"$3\" --save \"$4\" --out \"$5\" && \"$6\" \"$5\" --base \"$7\""
                     ${DWC_PYTHON3} "${CMAKE_CURRENT_SOURCE_DIR}/tools/battle_stats.py" $<TARGET_FILE:dwc-native>
                     "${YDIE_ROM}" "${DWC_SLICE_SAVE}" "${PROJECT_SOURCE_DIR}/build/battle/stats_port.json"
                     $<TARGET_FILE:battle_stats> "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_battle_stats PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 3600 LABELS long SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
    # HP and TP between battles in both, outside and in the infirmary (docs/plano-remake-batalha.md, task 14).
    add_test(NAME remake_recovery_oracle
             COMMAND $<TARGET_FILE:recovery_oracle> $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${DWC_SLICE_SAVE}"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/continue_to_base.txt"
                     "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_recovery_oracle PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer"
                         TIMEOUT 1800 LABELS long SKIP_RETURN_CODE 77)
    # The care facts of docs/rom-facts.md ("Cuidado na base"), each checked in the recompiled game.
    find_program(DWC_PYTHON3 python3)
    add_test(NAME remake_care_facts
             COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/care_probe.py" --check
                     --native $<TARGET_FILE:dwc-native> --rom "${YDIE_ROM}" --save "${DWC_SLICE_SAVE}")
    set_tests_properties(remake_care_facts PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 600
                         SKIP_RETURN_CODE 77)
    # The growth facts of docs/rom-facts.md ("Evolução", "Treino", the HP and TP between battles and the infirmary),
    # each checked in the recompiled game: about 1.5 minutes a game session, 18 sessions.
    add_test(NAME remake_growth_facts
             COMMAND ${DWC_PYTHON3} -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/growth_probe.py" --check
                     --native $<TARGET_FILE:dwc-native> --rom "${YDIE_ROM}" --save "${DWC_SLICE_SAVE}"
                     --base "${CMAKE_BINARY_DIR}/remake/extract-test/a")
    set_tests_properties(remake_growth_facts PROPERTIES FIXTURES_REQUIRED "remake_slice_save;remake_base_layer" TIMEOUT 2400
                         LABELS long SKIP_RETURN_CODE 77)
  endif()
endif()

# The ROM side: reads the player's ROM for the remake (species, sprites), never anything from the repository.
if(TARGET ydie_rom)
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(ZLIB_USE_STATIC_LIBS ON)  # remake-extract goes to computers without our libraries
  endif()
  find_package(ZLIB REQUIRED)
  find_package(Threads REQUIRED)
  add_library(remake_rom STATIC
    rom/species_table.cpp
    rom/game_text.cpp
    rom/growth_tables.cpp
    rom/battle_tables.cpp
    rom/hunt_tables.cpp
    rom/shop_tables.cpp rom/item_icons.cpp
    rom/letter_tables.cpp
    rom/nitro_sprite.cpp
    rom/sound_data.cpp
    rom/sequence_player.cpp
    rom/qoa.cpp
    rom/audio_layer.cpp
    rom/png.cpp
    rom/upscale.cpp
    ${PROJECT_SOURCE_DIR}/third_party/xbrz/xbrz.cpp)
  target_include_directories(remake_rom PUBLIC rom PRIVATE ${PROJECT_SOURCE_DIR}/third_party/xbrz)
  target_link_libraries(remake_rom PUBLIC ntr_common ydie_rom remake_core PRIVATE ZLIB::ZLIB Threads::Threads)
  set_source_files_properties(${PROJECT_SOURCE_DIR}/third_party/xbrz/xbrz.cpp PROPERTIES COMPILE_OPTIONS -w)
  if(YDIE_BUILD_TESTS)
    add_executable(test_nitro_sprite rom/tests/test_nitro_sprite.cpp)
    target_link_libraries(test_nitro_sprite PRIVATE remake_rom)
    add_test(NAME remake_nitro_sprite COMMAND test_nitro_sprite)
    add_executable(test_sound_data rom/tests/test_sound_data.cpp)
    target_link_libraries(test_sound_data PRIVATE remake_rom)
    add_test(NAME remake_sound_data COMMAND test_sound_data)
    add_executable(test_sequence_player rom/tests/test_sequence_player.cpp)
    target_link_libraries(test_sequence_player PRIVATE remake_rom)
    add_test(NAME remake_sequence_player COMMAND test_sequence_player)
    add_executable(test_qoa rom/tests/test_qoa.cpp)
    target_link_libraries(test_qoa PRIVATE remake_rom)
    add_test(NAME remake_qoa COMMAND test_qoa)
  endif()
  add_executable(remake-extract rom/extract_main.cpp)
  target_link_libraries(remake-extract PRIVATE remake_rom)
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_link_options(remake-extract PRIVATE -static-libstdc++ -static-libgcc)
  endif()
  if(YDIE_BUILD_TESTS AND YDIE_ROM AND YDIE_BUILD_RUNTIME)
    find_program(DWC_PYTHON3 python3)
    # A decoded cell of the slice's Digimon must appear, exactly, in 60 shots of the base.
    add_test(NAME remake_nitro_sprite_oracle
             COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/rom/tests/sprite_in_screens.py"
                     $<TARGET_FILE:dwc-native> "${YDIE_ROM}" "${CMAKE_BINARY_DIR}/remake/slice.sav"
                     $<TARGET_FILE:remake-extract> "${CMAKE_BINARY_DIR}/remake/sprite-oracle")
    set_tests_properties(remake_nitro_sprite_oracle PROPERTIES FIXTURES_REQUIRED remake_slice_save TIMEOUT 180
                         SKIP_RETURN_CODE 77)
    add_test(NAME remake_extract
             COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/rom/tests/test_extract.py"
                     $<TARGET_FILE:remake-extract> "${YDIE_ROM}" "${CMAKE_BINARY_DIR}/remake/extract-test")
    set_tests_properties(remake_extract PROPERTIES TIMEOUT 120 FIXTURES_SETUP remake_base_layer)
    add_test(NAME remake_extract_audio
             COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/rom/tests/test_extract_audio.py"
                     $<TARGET_FILE:remake-extract> "${YDIE_ROM}" "${CMAKE_BINARY_DIR}/remake/audio-test")
    set_tests_properties(remake_extract_audio PROPERTIES TIMEOUT 120 FIXTURES_SETUP remake_audio)
    # The songs against the recompiled game's own sound, on the way to the farm.
    add_test(NAME remake_sound_reference
             COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound_reference.py" $<TARGET_FILE:dwc-native>
                     $<TARGET_FILE:remake-extract> "${YDIE_ROM}" "${CMAKE_BINARY_DIR}/remake/audio-test/a/audio"
                     "${PROJECT_SOURCE_DIR}/tests/scenarios/boot_to_hub.txt" "${CMAKE_BINARY_DIR}/remake/sound-reference")
    set_tests_properties(remake_sound_reference PROPERTIES FIXTURES_REQUIRED remake_audio TIMEOUT 120 SKIP_RETURN_CODE 77)
  endif()
  if(YDIE_BUILD_TESTS AND YDIE_ROM)
    add_executable(test_species_table rom/tests/test_species_table.cpp)
    target_link_libraries(test_species_table PRIVATE remake_rom)
    add_test(NAME remake_species_table COMMAND test_species_table "${YDIE_ROM}")
    add_executable(test_species_layer rom/tests/test_species_layer.cpp)
    target_link_libraries(test_species_layer PRIVATE remake_rom)
    add_test(NAME remake_species_layer COMMAND test_species_layer "${YDIE_ROM}")
    add_executable(test_growth_layer rom/tests/test_growth_layer.cpp)
    target_link_libraries(test_growth_layer PRIVATE remake_rom)
    add_test(NAME remake_growth_layer COMMAND test_growth_layer "${YDIE_ROM}")
    add_executable(test_battle_layer rom/tests/test_battle_layer.cpp)
    target_link_libraries(test_battle_layer PRIVATE remake_rom)
    add_test(NAME remake_battle_layer COMMAND test_battle_layer "${YDIE_ROM}")
    add_executable(test_hunt_layer rom/tests/test_hunt_layer.cpp)
    target_link_libraries(test_hunt_layer PRIVATE remake_rom)
    add_test(NAME remake_hunt_layer COMMAND test_hunt_layer "${YDIE_ROM}")
    add_executable(test_shop_layer rom/tests/test_shop_layer.cpp)
    target_link_libraries(test_shop_layer PRIVATE remake_rom)
    add_test(NAME remake_shop_layer COMMAND test_shop_layer "${YDIE_ROM}")
    add_executable(test_letter_layer rom/tests/test_letter_layer.cpp)
    target_link_libraries(test_letter_layer PRIVATE remake_rom)
    add_test(NAME remake_letter_layer COMMAND test_letter_layer "${YDIE_ROM}")
  endif()
endif()

if(YDIE_BUILD_TESTS AND DWC_GODOT)
  # Godot loads extensions from the project's .godot/extension_list.cfg, which only an import writes.
  add_test(NAME remake_godot_import COMMAND "${DWC_GODOT}" --headless --path "${DWC_REMAKE_PROJECT}" --import)
  set_tests_properties(remake_godot_import PROPERTIES FIXTURES_SETUP remake_godot_project TIMEOUT 120)
  add_test(NAME remake_godot
           COMMAND "${DWC_GODOT}" --headless --path "${DWC_REMAKE_PROJECT}" -s res://tests/run_tests.gd)
  # The bridge's live test uses the slice save (made by remake_slice_save when there is a ROM).
  set_tests_properties(remake_godot PROPERTIES FIXTURES_REQUIRED "remake_godot_project;remake_slice_save" TIMEOUT 300)
  # The ROM cache (RomCache) runs this build's extractor on the configured ROM.
  if(TARGET remake-extract)
    set(DWC_REMAKE_ENV "DWC_ROM=${YDIE_ROM};DWC_REMAKE_EXTRACT=$<TARGET_FILE:remake-extract>")
    set_tests_properties(remake_godot PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The packaged game, made and played (about three minutes, more the first time).
  if(YDIE_ROM)
    add_test(NAME remake_package
             COMMAND python3 -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/package_acceptance.py" "${PROJECT_SOURCE_DIR}"
                     "${YDIE_ROM}" "${PROJECT_SOURCE_DIR}/build/remake-release/test")
    set_tests_properties(remake_package PROPERTIES TIMEOUT 1500 SKIP_RETURN_CODE 77 RUN_SERIAL ON LABELS "display;long")
  endif()
  # Pictures of the scenes (Godot's movie writer): they open windows, so they carry the label "display".
  find_program(DWC_PYTHON3 python3)
  add_test(NAME remake_farm_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" farm "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/shots")
  set_tests_properties(remake_farm_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  add_test(NAME remake_sky_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" sky "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/shots-sky")
  set_tests_properties(remake_sky_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  add_test(NAME remake_post_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" post "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/shots-post")
  set_tests_properties(remake_post_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 400
                       SKIP_RETURN_CODE 77 LABELS display)
  add_test(NAME remake_menu_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" menu "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/shots-menu")
  set_tests_properties(remake_menu_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  # The battle's pictures (docs/plano-remake-batalha.md, task 18) in build/battle/shots, on the ROM's own layers.
  add_test(NAME remake_battle_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" battle "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/battle/shots")
  set_tests_properties(remake_battle_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_battle_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  add_test(NAME remake_hunt_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" hunt "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/hunt/shots")
  set_tests_properties(remake_hunt_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_hunt_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The practice battle's pictures on the ROM's layers (docs/plano-remake-treino.md, task 6).
  add_test(NAME remake_practice_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" practice "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/practice/shots")
  set_tests_properties(remake_practice_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_practice_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  add_test(NAME remake_shop_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" shop "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/shop/shots")
  set_tests_properties(remake_shop_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_shop_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The letters' pictures on the ROM's layers (docs/plano-remake-cartas.md, task 6).
  add_test(NAME remake_mail_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" mail "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/mail/shots")
  set_tests_properties(remake_mail_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_mail_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The sheet and the care panel of a sick Digimon (docs/plano-remake-cuidado-completo.md, task 5).
  add_test(NAME remake_health_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" health "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/health/shots")
  set_tests_properties(remake_health_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_health_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # An egg's legacy and who hatches with it (docs/desenho-remake-heranca.md).
  add_test(NAME remake_legacy_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" legacy "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/legacy/shots")
  set_tests_properties(remake_legacy_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_legacy_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  add_test(NAME remake_cage_shots
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shots.py" cages "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${PROJECT_SOURCE_DIR}/build/cages/shots")
  set_tests_properties(remake_cage_shots PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       SKIP_RETURN_CODE 77 LABELS display)
  if(TARGET remake-extract)
    set_tests_properties(remake_cage_shots PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The vertical slice end to end, with the recompiled game behind the bridge.
  add_test(NAME remake_slice_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/slice_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/acceptance")
  set_tests_properties(remake_slice_acceptance PROPERTIES FIXTURES_REQUIRED "remake_godot_project;remake_slice_save"
                       TIMEOUT 400 RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # Basic care through the sheet on the core, against the core alone; no dwc-native may run meanwhile (RUN_SERIAL).
  add_test(NAME remake_care_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/care_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/care-acceptance" $<TARGET_FILE:remake-care-replay>)
  set_tests_properties(remake_care_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The save end to end from the title screen, twice, against the core alone; the player's save is left alone.
  add_test(NAME remake_save_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/save_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/save-acceptance" $<TARGET_FILE:remake-care-replay>)
  set_tests_properties(remake_save_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # Training and evolution end to end from the title screen, twice, on the growth fixture's layers.
  add_test(NAME remake_growth_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/growth_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/growth-acceptance")
  set_tests_properties(remake_growth_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The battle end to end from the title screen, twice, on the battle fixture's layers: three titles to rank 2, then
  # the Rookie's deadline (docs/plano-remake-batalha.md, task 19).
  add_test(NAME remake_battle_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/battle_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/battle-acceptance")
  set_tests_properties(remake_battle_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The championship end to end, with the controller only (docs/plano-remake-campeonato.md, task 10).
  add_test(NAME remake_event_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/event_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/event-acceptance")
  set_tests_properties(remake_event_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The hunt end to end, twice, with the controller and the recorded moves (docs/plano-remake-caca.md, task 14).
  add_test(NAME remake_hunt_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/hunt_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/hunt-acceptance")
  set_tests_properties(remake_hunt_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The practice battle end to end, twice, with the controller (docs/plano-remake-treino.md, task 6).
  add_test(NAME remake_practice_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/practice_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/practice-acceptance")
  set_tests_properties(remake_practice_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  add_test(NAME remake_shop_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/shop_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/shop-acceptance")
  set_tests_properties(remake_shop_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The letters end to end, twice, with the controller (docs/plano-remake-cartas.md, task 6).
  add_test(NAME remake_mail_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/mail_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/mail-acceptance")
  set_tests_properties(remake_mail_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 900
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # Sickness and its cure end to end, with the controller (docs/plano-remake-cuidado-completo.md, task 5).
  add_test(NAME remake_health_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/health_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/health-acceptance")
  set_tests_properties(remake_health_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  add_test(NAME remake_cage_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/cage_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/cage-acceptance")
  set_tests_properties(remake_cage_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 300
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The clock, the controls, the saves, the text and the colours end to end (docs/plano-remake-conforto.md, task 7).
  add_test(NAME remake_comfort_acceptance
           COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/comfort_acceptance.py" "${DWC_GODOT}"
                   "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/comfort-acceptance")
  set_tests_properties(remake_comfort_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 240
                       RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display)
  # The sound end to end on the ROM's own sounds, without playing it aloud (docs/plano-remake-som.md, task 7).
  if(TARGET remake-extract)
    add_test(NAME remake_sound_acceptance
             COMMAND "${DWC_PYTHON3}" -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/sound_acceptance.py" "${DWC_GODOT}"
                     "${DWC_REMAKE_PROJECT}" "${CMAKE_BINARY_DIR}/remake/sound-acceptance")
    set_tests_properties(remake_sound_acceptance PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 240
                         RUN_SERIAL ON SKIP_RETURN_CODE 77 LABELS display ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
  # The relief and the glow of a pack's art, drawn.
  add_test(NAME remake_relief
           COMMAND "${DWC_GODOT}" --audio-driver Dummy --path "${DWC_REMAKE_PROJECT}" --resolution 640x360
                   -s res://tests/launch.gd -- --script res://tests/relief.gd)
  set_tests_properties(remake_relief PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 120 RUN_SERIAL ON
                       LABELS display)
  # Frame times on this machine's GPU (60 fps budget); run alone (RUN_SERIAL), it measures the machine.
  add_test(NAME remake_perf
           COMMAND "${DWC_GODOT}" --audio-driver Dummy --path "${DWC_REMAKE_PROJECT}" --resolution 1920x1080
                   -s res://tests/launch.gd
                   -- --script res://tests/perf.gd --offline)
  set_tests_properties(remake_perf PROPERTIES FIXTURES_REQUIRED remake_godot_project TIMEOUT 120 RUN_SERIAL ON
                       LABELS "display;perf")
  if(TARGET remake-extract)
    set_tests_properties(remake_farm_shots remake_sky_shots remake_post_shots remake_menu_shots remake_perf
                         remake_slice_acceptance remake_save_acceptance PROPERTIES ENVIRONMENT "${DWC_REMAKE_ENV}")
  endif()
endif()
