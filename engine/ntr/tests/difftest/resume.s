@ ydie: a coroutine made with setjmp and longjmp, for difftest.py's `resume` category. Written for this test; it is not
@ taken from any game. Each call runs a step and returns -1; the next one makes its frame again at the same
@ place in the stack and goes back into the middle of the function, after the call that saved the registers.
    .syntax unified
    .arm
    .globl  save, restore, coroutine, driver, driver_end, stop
stop:                               @ where the test's return address points
    bx      lr

save:                               @ setjmp(r0): 0 now, restore's r1 when it comes back
    stm     r0, {r4-r11, sp, lr}
    mov     r0, #0
    bx      lr

restore:                            @ longjmp(r0, r1)
    ldm     r0, {r4-r11, sp, lr}
    movs    r0, r1
    moveq   r0, #1
    bx      lr

@ r0: the context, followed by a word that adds up what was done. r1: 0 for the first call, then what `save` returns.
coroutine:
    push    {r3-r11, lr}
    mov     r10, r0
    cmp     r1, #0
    blne    restore
    ldr     r7, [r10, #40]          @ first call only
    and     r6, r7, #3
    add     r6, r6, #1
1:  mov     r0, r10                 @ a step in a loop, whose head is before the place to go back to
    bl      save
    cmp     r0, #0
    mvneq   r0, #0
    popeq   {r3-r11, pc}
    add     r7, r7, r0, lsl r6
    str     r7, [r10, #40]
    subs    r6, r6, #1
    bne     1b
    mov     r0, r10                 @ a step on its own
    bl      save
    movs    r5, r0
    mvneq   r0, #0
    popeq   {r3-r11, pc}
    eor     r0, r7, r5, ror #3
    pop     {r3-r11, pc}

driver:
    push    {r4-r11, lr}
    sub     sp, sp, #44
    str     r0, [sp, #40]
    mov     r4, #0
2:  mov     r0, sp
    mov     r1, r4
    bl      coroutine
    add     r4, r4, #1
    cmn     r0, #1
    beq     2b
    add     sp, sp, #44
    pop     {r4-r11, pc}
driver_end:
