/* Arranque: sin interrupciones, .bss a cero, pila y salto a main. */
    .section .text.start, "ax"
    .set noreorder
    .global _start
_start:
    mtc0  $zero, $12            /* SR = 0: interrupciones deshabilitadas */
    nop
    nop
    la    $t0, __bss_start
    la    $t1, __bss_end
1:  sltu  $t2, $t0, $t1
    beqz  $t2, 2f
    nop
    sw    $zero, 0($t0)
    b     1b
    addiu $t0, $t0, 4
2:  li    $sp, 0x801FFFF0
    jal   main
    nop
3:  b     3b
    nop
