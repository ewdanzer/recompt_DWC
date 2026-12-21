# The game layer: what this port knows about Digimon World Championship (USA), and the recompiled game itself.

# ---- the supported ROM's facts, from config/ydie/rom.toml (one source for the guard script and the program) ----
set(YDIE_CONFIG ${PROJECT_SOURCE_DIR}/config/ydie)
set(_toml_path ${YDIE_CONFIG}/rom.toml)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_toml_path})
file(READ ${_toml_path} _toml)

# `out` = the value of `key` in a section's text (rom.toml has '[' only in its section headers).
function(ydie_toml_value out text key)
  if(NOT text MATCHES "\n${key} *= *\"?([0-9A-Za-z_]+)\"?")
    message(FATAL_ERROR "config/ydie/rom.toml: no '${key}' in\n${text}")
  endif()
  set(${out} ${CMAKE_MATCH_1} PARENT_SCOPE)
endfunction()
function(ydie_toml_section out name)
  string(REGEX MATCH "\n\\[${name}\\][^[]*" s "\n${_toml}")
  if(NOT s)
    message(FATAL_ERROR "config/ydie/rom.toml: no [${name}] section")
  endif()
  set(${out} "${s}" PARENT_SCOPE)
endfunction()

ydie_toml_section(_rom rom)
ydie_toml_value(YDIE_ROM_SHA1 "${_rom}" sha1)
ydie_toml_value(YDIE_ROM_USED_SIZE "${_rom}" used_size)
foreach(_p ARM9 ARM7)
  string(TOLOWER ${_p} _s)
  ydie_toml_section(_sec ${_s})
  ydie_toml_value(YDIE_${_p}_ROM_OFFSET "${_sec}" rom_offset)
  ydie_toml_value(YDIE_${_p}_ENTRY "${_sec}" entry)
  ydie_toml_value(YDIE_${_p}_RAM "${_sec}" ram_address)
  ydie_toml_value(YDIE_${_p}_SIZE "${_sec}" size)
  ydie_toml_value(YDIE_${_p}_SHA1 "${_sec}" sha1)
endforeach()
string(REGEX MATCHALL "\\[\\[overlay\\]\\][^[]*" _ovs "${_toml}")
list(LENGTH _ovs _ov_count)
if(NOT _ov_count EQUAL 22)
  message(FATAL_ERROR "config/ydie/rom.toml: ${_ov_count} [[overlay]] entries, 22 expected")
endif()
set(YDIE_OVERLAY_FACTS "")
foreach(_ov IN LISTS _ovs)
  ydie_toml_value(_id "\n${_ov}" id)
  ydie_toml_value(_size "\n${_ov}" size)
  ydie_toml_value(_bss "\n${_ov}" bss)
  ydie_toml_value(_sha1 "\n${_ov}" sha1)
  string(APPEND YDIE_OVERLAY_FACTS "    {${_id}, ${_size}, ${_bss}, \"${_sha1}\"},\n")
endforeach()
configure_file(rom_facts.inc.in ${CMAKE_CURRENT_BINARY_DIR}/ydie_rom_facts.inc @ONLY)

add_library(ydie_rom STATIC known_rom.cpp)
target_include_directories(ydie_rom PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(ydie_rom PUBLIC ntr_common)

if(EMSCRIPTEN)
  # In a browser the engine translates the game itself (web/).
  add_library(ydie_host STATIC ydie_hooks.cpp)
  target_include_directories(ydie_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(ydie_host PUBLIC ntr_runtime ydie_rom)
  return()
endif()

add_executable(ydie-romcheck romcheck.cpp)
target_link_libraries(ydie-romcheck PRIVATE ydie_rom)

# The host side of the game module: its hooks and its loader.
add_library(ydie_host STATIC ydie_hooks.cpp game_module.cpp)
target_include_directories(ydie_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ydie_host PUBLIC ntr_runtime ydie_rom PRIVATE ${CMAKE_DL_LIBS})

# ---- the game, recompiled from your ROM at build time: build/<preset>/libydie_game.so (never committed) ----
if(YDIE_ROM)
  set(YDIE_GEN_DIR ${CMAKE_BINARY_DIR}/generated)
  set(YDIE_GEN_SOURCES ${YDIE_GEN_DIR}/func_table.c)
  foreach(i RANGE 63)  # ntr-recomp writes 64 shards
    string(LENGTH "${i}" _len)
    if(_len EQUAL 1)
      set(i "00${i}")
    elseif(_len EQUAL 2)
      set(i "0${i}")
    endif()
    list(APPEND YDIE_GEN_SOURCES ${YDIE_GEN_DIR}/funcs_${i}.c)
  endforeach()

  # ydie-romcheck refuses any other ROM first; ntr-recomp then takes it even if it is a trimmed copy of the known dump
  # (its own check only knows the whole-file hash).
  add_custom_command(
    OUTPUT ${YDIE_GEN_SOURCES} ${YDIE_GEN_DIR}/funcs.h
    COMMAND ydie-romcheck "${YDIE_ROM}"
    COMMAND ntr-recomp --rom "${YDIE_ROM}" --config "${YDIE_CONFIG}" --out "${YDIE_GEN_DIR}"
            --report "${CMAKE_BINARY_DIR}/recomp_report.txt" --allow-unknown-rom
    DEPENDS ydie-romcheck ntr-recomp ${YDIE_CONFIG}/functions.txt ${YDIE_CONFIG}/hooks.txt ${YDIE_CONFIG}/regions.txt
            "${YDIE_ROM}"
    COMMENT "Recompiling the game code from your ROM"
    VERBATIM)

  # Freestanding: the runtime's services come in through a table when the module is loaded (ntr/recomp.h), so it
  # links against nothing.
  add_library(ydie_game MODULE ${YDIE_GEN_SOURCES})
  target_include_directories(ydie_game PRIVATE ${YDIE_GEN_DIR} ${PROJECT_SOURCE_DIR}/engine/ntr/runtime/include)
  target_compile_definitions(ydie_game PRIVATE NTR_GAME_MODULE=1)
  set_target_properties(ydie_game PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    C_VISIBILITY_PRESET hidden)
  set(YDIE_GAME_OPT -O1 CACHE STRING "Optimization flag for the recompiled game code")
  option(YDIE_TRACE_ENTRY "Record every recompiled function entry (slow; for debugging crashes)" OFF)
  target_compile_options(ydie_game PRIVATE -w -ffreestanding -fno-stack-protector ${YDIE_GAME_OPT})
  target_link_options(ydie_game PRIVATE -nostdlib)
  if(YDIE_TRACE_ENTRY)
    target_compile_definitions(ydie_game PRIVATE NTR_TRACE_ENTRY)
  endif()
else()
  message(STATUS "YDIE_ROM not set (and no rom/YDIE.nds): the game module is not built")
endif()
