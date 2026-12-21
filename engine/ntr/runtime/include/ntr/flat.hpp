// ydie: the game as WebAssembly (recomp/wasm.hpp) for a runtime built with NTR_FLAT. How to load it:
//   1. recomp::emit_wasm with flat_env(), or a WasmGame kept from an earlier visit whose environment was the same;
//   2. grow the table of the program by WasmGame::function_count and instantiate WasmGame::module with the imports
//      { e: { 0: table.get(flat_import(0)), ..., m: memory, t: table } };
//   3. FlatGame::code for Runtime::create.
#pragma once

#include <cstdint>
#include <vector>

#include "ntr/runtime.hpp"
#include "recomp/wasm.hpp"

namespace ntr {

// The addresses the game's code refers to. The caller fills in the rest (hooks, table_base).
recomp::WasmEnv flat_env();

// Table index of the runtime's function for import `i` (NTR_WASM_IMPORTS).
uint32_t flat_import(uint32_t i);

struct FlatGame {
    FlatGame(const recomp::WasmGame& game, uint32_t table_base);
    GameCode code() const;

    uint32_t table_base;
    std::vector<NtrFuncEntry> functions;
    std::vector<NtrOverlayInfo> overlays;
    std::vector<NtrSite> sites;
};

}  // namespace ntr
