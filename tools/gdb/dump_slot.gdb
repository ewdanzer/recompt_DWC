# Dump the ARM9 overlay slot from a running melonDS (GDB stub on :3333) to
# build/gdb/slot_gdb.bin, for tools/ovl_check.py:
#   gdb-multiarch -batch -x tools/gdb/dump_slot.gdb
#   python3 -I tools/ovl_check.py extract/ build/gdb/
set pagination off
set confirm off
set architecture armv5te
target remote :3333
info registers pc cpsr
shell mkdir -p build/gdb
dump binary memory build/gdb/slot_f999999.bin 0x02112D80 0x02192F80
detach
