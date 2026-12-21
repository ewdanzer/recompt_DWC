@ ydie: a block of hand-written ARM code for difftest.py's `whole` category (regions.txt, `whole`). Written for this
@ test; it is not taken from any game. It breaks the call/return conventions the way hand-written video decoders do: a
@ return address pushed in one routine and popped in another, calls and jumps through tables of absolute addresses,
@ return addresses made from pc, conditional calls and returns.
    .syntax unified
    .arm
    .globl  outside_fn, outside_caller, block, block_end, block_entry, block_entry2, stop
stop:                               @ where the test's return address points
    bx      lr

@ Ordinary functions outside the block.
outside_fn:
    add     r0, r0, #0x11
    eor     r9, r9, r0
    bx      lr
outside_caller:
    push    {r4, lr}
    bl      block_entry
    add     r0, r0, #1
    pop     {r4, pc}

    .balign 32
block:
steps:
    .word   step_split
    .word   step_leaf
    .word   step_outside
    .word   step_tail_outside
kinds:
    .word   kind_one
    .word   kind_two

@ r0: what to do. Four steps picked by two bits each, then the rest of the patterns.
block_entry:
    push    {r4-r11, ip, lr}
    mov     r4, r0
    mov     r5, #4
1:  and     r6, r4, #3
    adr     r7, steps
    ldr     r6, [r7, r6, lsl #2]
    mov     lr, pc
    mov     pc, r6
    add     r0, r0, r8
    lsr     r4, r4, #2
    subs    r5, r5, #1
    bne     1b
    tst     r0, #4
    bleq    leaf_even
    blne    leaf_odd
    adr     r9, leaf_odd
    add     lr, pc, #4              @ returns past the next two instructions
    mov     pc, r9
    mov     r0, #0
    str     r0, [sp, #-8]
    cmp     r10, r0
    bl      return_if_ge
    adr     r9, step_leaf
    blx     r9
    pop     {r4-r11, ip, lr}
    mov     pc, lr

@ Pushes the return address; `finish`, in another routine, pops it after a call of its own changed lr.
step_split:
    push    {r11, ip, lr}
    mov     r11, r0
    and     r8, r5, #1
    adr     r7, kinds
    ldr     r8, [r7, r8, lsl #2]
    mov     pc, r8

step_leaf:
    adds    r8, r4, r4, lsl #29
    movpl   pc, lr
    rsb     r8, r8, #0
    mov     pc, lr

step_outside:
    str     lr, [sp, #-4]!
    bl      outside_fn
    mov     r8, r0, lsl #1
    ldm     sp!, {pc}

step_tail_outside:                  @ the outside function returns into the block
    mov     r8, #3
    b       outside_fn

kind_one:
    mov     ip, #5
    b       finish
kind_two:
    mov     ip, #2
finish:
    bl      leaf_odd
    subs    ip, ip, #1
    bne     finish
    add     r8, r11, r0
    pop     {r11, ip, pc}

leaf_even:
    eor     r0, r0, r0, ror #7
    mov     pc, lr
leaf_odd:
    add     r0, r0, r0, lsl #3
    mov     pc, lr

return_if_ge:
    push    {r4, lr}
    addge   r0, r0, #0x100
    popge   {r4, pc}
    sub     r0, r0, #0x200
    pop     {r4, pc}

@ A second entry that does keep to the conventions, ending in a computed jump out of the block.
block_entry2:
    push    {r4, lr}
    ldr     r4, 2f
    bl      leaf_even
    mov     r1, r4
    pop     {r4, lr}
    bx      r1
2:  .word   outside_fn
block_end:
