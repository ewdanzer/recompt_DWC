#include "ydie_hooks.hpp"

#include <cstring>

#include "ntr/nitro.h"

namespace {

// OS_IrqHandler (itcm:0x01FF8000 [A]) loads the IRQ table's address from its literal at itcm:0x01FF8060 and sets LR to
// OS_IrqHandler_ThreadSwitch (itcm:0x01FF8068 [A]) before jumping to the handler.
constexpr uint32_t kOsIrqTable = 0x027E0000;  // OS_IRQTable, at the start of DTCM
constexpr uint32_t kOsIrqHandlerThreadSwitch = 0x01FF8068;

}  // namespace

extern "C" void ydie_os_irq_handler(NtrCpu* c) { ntr::nitro::irq_handler(c, kOsIrqTable, kOsIrqHandlerThreadSwitch); }

void* ydie::find_hook(const char* name) {
    static const struct {
        const char* name;
        void* fn;
    } kHooks[] = {
        {"ydie_os_irq_handler", reinterpret_cast<void*>(&ydie_os_irq_handler)},
        {"ntr_nitro_save_context", reinterpret_cast<void*>(&ntr_nitro_save_context)},
        {"ntr_nitro_load_context", reinterpret_cast<void*>(&ntr_nitro_load_context)},
        {"ntr_nitro_init_context", reinterpret_cast<void*>(&ntr_nitro_init_context)},
    };
    for (const auto& h : kHooks)
        if (std::strcmp(h.name, name) == 0) return h.fn;
    return nullptr;
}
