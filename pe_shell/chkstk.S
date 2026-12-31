    .text
    .globl __chkstk
    .p2align 2
__chkstk:
    cbz x15, 2f
    lsl x16, x15, #4
    mov x17, sp
1:
    sub x17, x17, #4096
    ldr xzr, [x17]
    subs x16, x16, #4096
    b.gt 1b
2:
    ret
