# The browser version (docs/plano-web.md). build/web/site/ is what is published: the page and the engine, no game.
set(SITE ${CMAKE_BINARY_DIR}/site)
set(YDIE_CONFIG ${PROJECT_SOURCE_DIR}/config/ydie)

add_executable(engine engine.cpp)
target_link_libraries(engine PRIVATE ydie_host ydie_rom ntr_recomp)
set_target_properties(engine PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${SITE} SUFFIX .mjs)
target_link_options(engine PRIVATE
  $<$<BOOL:${WEB_NAMES}>:--profiling-funcs> -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,worker,node
  -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=128MB -sMAXIMUM_MEMORY=1GB -sSTACK_SIZE=1MB
  -sALLOW_TABLE_GROWTH -sMALLOC=emmalloc
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP16,HEAP64,wasmTable,wasmMemory,UTF8ToString)
set(_config functions.txt hooks.txt regions.txt)
foreach(f IN LISTS _config)
  target_link_options(engine PRIVATE "SHELL:--embed-file ${YDIE_CONFIG}/${f}@/ydie/${f}")
  set_property(TARGET engine APPEND PROPERTY LINK_DEPENDS ${YDIE_CONFIG}/${f})
endforeach()

# The page's own files, next to the engine.
file(GLOB _page CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.mjs ${CMAKE_CURRENT_SOURCE_DIR}/*.html
     ${CMAKE_CURRENT_SOURCE_DIR}/*.css ${CMAKE_CURRENT_SOURCE_DIR}/*.svg ${CMAKE_CURRENT_SOURCE_DIR}/*.webmanifest)
set(_copied)
foreach(f IN LISTS _page)
  get_filename_component(_name ${f} NAME)
  add_custom_command(OUTPUT ${SITE}/${_name}
    COMMAND ${CMAKE_COMMAND} -E copy ${f} ${SITE}/${_name}
    DEPENDS ${f} VERBATIM)
  list(APPEND _copied ${SITE}/${_name})
endforeach()
add_custom_command(OUTPUT ${SITE}/LICENSE.txt
  COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/LICENSE ${SITE}/LICENSE.txt
  DEPENDS ${PROJECT_SOURCE_DIR}/LICENSE VERBATIM)
add_custom_target(site ALL DEPENDS ${_copied} ${SITE}/LICENSE.txt engine)

# Tests (ctest --preset web). The ones that play need the player's ROM; the native program is what they compare with.
find_program(WEB_PYTHON3 python3)
set(WEB_ROM "${PROJECT_SOURCE_DIR}/rom/YDIE.nds" CACHE FILEPATH "The ROM for the browser version's tests")
set(WEB_NATIVE "${PROJECT_SOURCE_DIR}/build/dev/dwc-native" CACHE FILEPATH "The native program (preset dev)")
set(_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests)
add_test(NAME web_unit COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} --test ${_tests}/unit.mjs)
set(_rom_option)
if(EXISTS "${WEB_ROM}")
  # Public tables that the game has too: 2/pi, the BIOS's notes and volumes, IMA ADPCM's steps.
  set(_rom_option --rom ${WEB_ROM} --known ${EMSCRIPTEN_SYSROOT}/lib/wasm32-emscripten/libc.a
      --known "$<FILTER:$<TARGET_OBJECTS:melonds_core>,INCLUDE,/FreeBIOS\\.cpp>"
      --known "$<FILTER:$<TARGET_OBJECTS:melonds_core>,INCLUDE,/SPU\\.cpp>")
endif()
add_test(NAME web_no_game_data
         COMMAND ${WEB_PYTHON3} -I ${PROJECT_SOURCE_DIR}/tools/check_no_game_data.py --site ${SITE} ${_rom_option})
if(EXISTS "${WEB_ROM}" AND EXISTS "${WEB_NATIVE}")
  # Every frame's picture and memory as the native program's, up to the end of the first battle, all of it recompiled.
  add_test(NAME web_as_native
           COMMAND ${WEB_PYTHON3} -I ${_tests}/as_native.py --node ${CMAKE_CROSSCOMPILING_EMULATOR} --site ${SITE}
                   --rom ${WEB_ROM} --native ${WEB_NATIVE} --frames 38400
                   ${PROJECT_SOURCE_DIR}/tests/scenarios/boot_to_hub.txt
                   ${PROJECT_SOURCE_DIR}/tests/scenarios/hub_to_hunt.txt
                   ${PROJECT_SOURCE_DIR}/tests/scenarios/hunt_to_battle.txt)
  set_tests_properties(web_as_native PROPERTIES TIMEOUT 900)
endif()
