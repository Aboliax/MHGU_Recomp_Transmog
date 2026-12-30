    .section .nrohdr, "ax"
    .global __nro_start
__nro_start:
    b .                      @ entry (unused by the plugin loader)
    .word __mod0 - __nro_start
    .space 0x78
    .section .rodata.mod0, "a"
    .balign 4
__mod0:
    .ascii "MOD0"
    .word _DYNAMIC - __mod0
    .word 0, 0, 0, 0, 0
