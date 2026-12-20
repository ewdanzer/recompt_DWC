// Prints Ghidra's decompilation of functions, for use from the command line (see decomp.sh).
// Usage: -postScript DecompileAt.java <module:addr>...   e.g. arm9:0x0200775c ov009:0x02113a40
//        -postScript DecompileAt.java --blocks           lists the memory blocks and their address spaces
// module is arm9 (or main), itcm, dtcm or ovNNN; the address is hex.
//@category dsd

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;

public class DecompileAt extends GhidraScript {
    private static final String MARK = "@@ ";

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length == 0 || args[0].equals("--blocks")) {
            for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
                emit(String.format("%-28s %s - %s  space=%s",
                    block.getName(), block.getStart(), block.getEnd(),
                    block.getStart().getAddressSpace().getName()));
            }
            return;
        }

        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        try {
            for (String arg : args) {
                Address address = resolve(arg);
                if (address == null) {
                    emit("// " + arg + ": no memory block for this module and address");
                    continue;
                }
                Function function = getFunctionContaining(address);
                if (function == null) {
                    emit("// " + arg + ": no function at " + address);
                    continue;
                }
                DecompileResults results = decompiler.decompileFunction(function, 120, monitor);
                emit("// " + arg + "  " + function.getName() + " @ " + function.getEntryPoint());
                if (results.decompileCompleted()) {
                    for (String line : results.getDecompiledFunction().getC().split("\n")) {
                        emit(line);
                    }
                } else {
                    emit("// decompile failed: " + results.getErrorMessage());
                }
            }
        } finally {
            decompiler.dispose();
        }
    }

    // Lines carry a marker so decomp.sh can strip Ghidra's log noise.
    private void emit(String line) {
        println(MARK + line);
    }

    private Address resolve(String arg) {
        int colon = arg.indexOf(':');
        String module = colon >= 0 ? arg.substring(0, colon).toLowerCase() : "arm9";
        String hex = (colon >= 0 ? arg.substring(colon + 1) : arg).toLowerCase().replace("0x", "");
        long offset = Long.parseUnsignedLong(hex, 16);

        boolean main = module.equals("arm9") || module.equals("main");
        for (MemoryBlock block : currentProgram.getMemory().getBlocks()) {
            String name = block.getName().toLowerCase();
            boolean overlaySpace = block.getStart().getAddressSpace().isOverlaySpace();
            if (main ? overlaySpace : !name.contains(module)) {
                continue;
            }
            Address candidate = block.getStart().getAddressSpace().getAddress(offset);
            if (block.contains(candidate)) {
                return candidate;
            }
        }
        return null;
    }
}
