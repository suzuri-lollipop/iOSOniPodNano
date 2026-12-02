    .section .text.entry, "ax"
    .arm
    .global _start
    .extern recovery_main
    .extern __bss_start
    .extern __bss_end

_start:
    /* Entry from U-Boot ("go 0x09e00000") */
    push    {r4-r11, lr}

    /* Clean payload D-cache and invalidate I-cache for repeat loads */
    ldr     r0, =0x09e00000
    ldr     r1, =0x09e10000
0:
    mcr     p15, 0, r0, c7, c10, 1
    add     r0, r0, #32
    cmp     r0, r1
    blo     0b
    dsb     sy
    mov     r2, #0
    mcr     p15, 0, r2, c7, c5, 0
    mcr     p15, 0, r2, c7, c5, 6
    dsb     sy
    isb

    /* Zero .bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:
    cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    bl      recovery_main

    /* Clean 256 KiB report buffer (0x0b900000) for DFU upload */
    ldr     r0, =0x0b900000
    ldr     r1, =0x0b940000
2:
    mcr     p15, 0, r0, c7, c10, 1
    add     r0, r0, #32
    cmp     r0, r1
    blo     2b

    /* Clean/invalidate payload region and I-cache before return */
    ldr     r0, =0x09e00000
    ldr     r1, =0x09e10000
3:
    mcr     p15, 0, r0, c7, c14, 1
    add     r0, r0, #32
    cmp     r0, r1
    blo     3b
    dsb     sy
    mov     r2, #0
    mcr     p15, 0, r2, c7, c5, 0
    mcr     p15, 0, r2, c7, c5, 6
    dsb     sy
    isb

    pop     {r4-r11, pc}
