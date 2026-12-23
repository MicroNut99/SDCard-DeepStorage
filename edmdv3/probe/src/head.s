| MDOS.BIN's first bytes, as the V3's boot program expects them (it loads 32 KB to 0xFF0000 and jumps to the first long).
| 0xFF0020-0xFF07FF stay empty: the boot program may put its own service block there.
        .section .head,"ax"
        .long   start
        .long   vint
        .long   hint
        .long   fault
        .word   0x0001,0x0300,0,0
        .word   0xFFFF,0xFFFF,0xFFFF,0xFFFF
| the service block's head as every V3 menu file carries it (its mode numbers and bits), in case it is looked at
        .ascii  "BIOS"
        .word   0x0010,0,2,0,8,3,0,0x0800,8,0x10,0x20,0x40,0,1,2,3,4,5,0,0,0,0
        .section .text
        .global start
start:  move.w  #0x2700,%sr
        movea.l #0x01000000,%sp
        lea     __bss_start,%a0
        lea     __bss_end,%a1
1:      cmpa.l  %a1,%a0
        bcc.s   2f
        clr.w   (%a0)+
        bra.s   1b
2:      jsr     probe
3:      bra.s   3b
| (the boot program's vectors push a1 before they jump here)
vint:
hint:   movea.l (%sp)+,%a1
        rte
fault:  move.w  #0x2700,%sr
        movea.l #0x01000000,%sp
        jsr     faulted
4:      bra.s   4b
