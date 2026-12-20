#include "game_module.hpp"

#include <dlfcn.h>

#include <cstdio>

#include "ntr/recomp.h"
#include "ydie_hooks.hpp"

namespace {

// The hook lookup the module is given: a name it needs that this program lacks says what is wrong.
void* find_hook_or_report(const char* name) {
    void* hook = ydie::find_hook(name);
    if (!hook) std::fprintf(stderr, "the game module needs the hook %s, which this program does not have\n", name);
    return hook;
}

}  // namespace

bool ydie::GameModule::load(const std::filesystem::path& path, std::string& error) {
    void* lib = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        const char* why = dlerror();
        error = "cannot load the game module " + path.string() + ": " + (why ? why : "unknown error");
        return false;
    }
    auto entry = reinterpret_cast<NtrGameLoadFn>(dlsym(lib, NTR_GAME_LOAD_SYMBOL));
    if (!entry) {
        error = path.string() + " is not a game module (no " NTR_GAME_LOAD_SYMBOL ")";
        dlclose(lib);
        return false;
    }
    NtrHostApi api;
    ntr_fill_host_api(&api);
    api.find_hook = find_hook_or_report;
    const NtrGameInfo* info = entry(&api);
    if (!info || info->abi != NTR_ABI_VERSION) {
        error = path.string() + " was not built for this version of the program (or lacks a hook it needs)";
        dlclose(lib);
        return false;
    }
    code_ = {info->functions, info->function_count, info->overlays, info->overlay_count};
    return true;
}
