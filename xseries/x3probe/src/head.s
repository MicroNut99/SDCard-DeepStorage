| x3probe - the Genesis-only X3 probe: vectors, header, start-up.  Everything after the start-up runs in work RAM.
        .text
        .long   0x00FFFE00, _start
        .rept   62
        .long   _crash
        .endr
| 0x100: "SEGA SSF" turns the EverDrive's extended SSF mapper on.  SRAM (the speed test's): 32 KB of save RAM on odd bytes, as a
| game declares it; the probe declares none, so the cart's menu keeps no save for it
        .ascii  "SEGA SSF        "
        .ascii  "(C)HOMEBREW 2026"
        .ifdef  SPEED
        .ascii  "MEGA EVERDRIVE X3 SPEED TEST, GENESIS ONLY      "
        .ascii  "MEGA EVERDRIVE X3 SPEED TEST, GENESIS ONLY      "
        .else
        .ascii  "MEGA EVERDRIVE X3 PROBE, GENESIS ONLY           "
        .ascii  "MEGA EVERDRIVE X3 PROBE, GENESIS ONLY           "
        .endif
        .ascii  "GM 14021968-03"
        .word   0
        .ascii  "J               "
        .long   0x00000000, 0x003FFFFF
        .long   0x00FF0000, 0x00FFFFFF
        .ifdef  SRAM
        .ascii  "RA"
        .byte   0xF8, 0x20
        .long   0x00200001, 0x00207FFF
        .else
        .ascii  "            "
        .endif
        .ascii  "            "
        .ascii  "                                        "
        .ascii  "JUE             "

        .org    0x200
        .globl  _start
_start:
        move.w  #0x2700,%sr
        lea     0x00FFFE00,%sp
        move.b  0xA10001,%d0
        andi.b  #0x0F,%d0
        beq.s   1f
        move.l  #0x53454741,0xA14000    | "SEGA": the consoles that ask for it
1:      move.w  #0x0100,0xA11100        | the Z80 off the bus, then held in reset: nobody else reads the cart
        move.w  #0x0000,0xA11200
        lea     0xC00011,%a0            | the PSG quiet
        move.b  #0x9F,(%a0)
        move.b  #0xBF,(%a0)
        move.b  #0xDF,(%a0)
        move.b  #0xFF,(%a0)
        lea     _ram_load,%a0           | the program into work RAM
        lea     _ram_start,%a1
        lea     _ram_end,%a2
2:      move.w  (%a0)+,(%a1)+
        cmpa.l  %a2,%a1
        bcs.s   2b
        lea     _bss_end,%a2
        moveq   #0,%d0
3:      cmpa.l  %a2,%a1
        bcc.s   4f
        move.w  %d0,(%a1)+
        bra.s   3b
4:      jmp     main

| an exception: the whole screen red, and stop
_crash:
        move.w  #0x2700,%sr
        move.l  #0xC0000000,0xC00004
        move.w  #0x000E,0xC00000
        move.w  #0x8700,0xC00004
5:      bra.s   5b
