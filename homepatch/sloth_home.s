@ SlothSlot HOME Menu patch, USA HOME Menu 0004003000008F02 v30720 (11.17).
@ When a cartridge is inserted at an idle HOME Menu, stock code moves the cursor to its tile.
@ This adds: after a short delay, confirm that tile the same way the A button does
@ (FUN_001d8c10(menu, 0, 0, 0, 0), as the frame update itself calls it at 0x2969bc).
@ All HOME addresses come from build_home_patch.py (--defsym), see the research notes.

    .arm
    .section .text
    .global sloth_event, sloth_idle

    .equ VARS, 0x382F00            @ unused tail of the last .bss page, zero at boot
    .equ READY, 0                  @ u8: HOME has been idle once, so the cartridge in at boot is known
    .equ PENDING, 1                @ u8: a cartridge was inserted and waits to be launched
    .equ CHECKED, 2                @ u8: the on/off file was looked at for this insertion
    .equ TRIED, 3                  @ u8: confirming once started something other than the game
    .equ TICK, 8                   @ u64: system tick at the insertion
    .equ CARD, 16                  @ u64: title ID of the cartridge already dealt with, -1 none
    .equ DELAY, 160867113          @ 0.6 s at 268111856 Hz
    .equ TIMEOUT, 2681118560       @ 10 s: closing a game can take several
    .equ RECORD, 0x32F578          @ HOME's cartridge record: [1] changed, [4] valid, [8] title ID
    .equ PATH_LEN, 24              @ "/3ds/SlothSlot/disabled" with its NUL
    .equ FS_SESSION, 0x32EFC8       @ HOME's fs:USER session object, handle at +0x10

@ Hook A, in HOME's cartridge refresh, right after it took the two system events: r0 = removed,
@ r4 = inserted. Every insertion passes here, also during transitions and quick swaps, which the
@ menu's own "changed" flag merges into one. Replaces "mov r8, #0"; keeps the flags and r0-r7.
sloth_event:
    push {r0, r1, r2, r3, r5, r6, r7, lr}
    mrs r5, cpsr
    mov r8, #0
    ldr r6, =VARS
    ldrb r1, [r6, #READY]
    cmp r1, #0
    beq 2f                          @ still booting: the first idle frame notes what's in
    cmp r0, #0
    beq 1f
    strb r8, [r6, #PENDING]         @ taken out (also forgets CARD if reinserted right away)
    mvn r1, #0
    str r1, [r6, #CARD]
    str r1, [r6, #(CARD + 4)]
1:  cmp r4, #0
    beq 2f
    mov r0, #1
    strb r0, [r6, #PENDING]
    strb r8, [r6, #CHECKED]
    strb r8, [r6, #TRIED]
    svc 0x28                        @ GetSystemTick
    str r0, [r6, #TICK]
    str r1, [r6, #(TICK + 4)]
2:  msr cpsr_f, r5
    pop {r0, r1, r2, r3, r5, r6, r7, pc}

@ Hook B, replaces "ldr r0, =0x3fd4" in the idle-only block of the menu frame update
@ (menu in r4, menu action is 0). Must leave r0 = 0x3fd4 when it does not fire.
sloth_idle:
    push {r1, r2, r3, r5, r6, lr}
    ldr r5, =VARS
    ldrb r0, [r5, #PENDING]
    cmp r0, #0
    beq 6f
    svc 0x28
    ldr r2, [r5, #TICK]
    ldr r3, [r5, #(TICK + 4)]
    subs r0, r0, r2                 @ elapsed ticks
    sbcs r1, r1, r3
    bne 5f
    ldr r2, =TIMEOUT
    cmp r0, r2
    bhi 5f                          @ too long ago (something else happened): give up
    ldr r2, =DELAY
    cmp r0, r2
    blo 7f
    add r0, r4, #0x3a00
    ldrb r1, [r0, #0x86]            @ fade or transition running
    ldrb r2, [r0, #0x87]
    orrs r1, r1, r2
    bne 7f
    ldr r6, =RECORD
    ldrb r1, [r6, #1]               @ the menu hasn't taken in the change yet
    cmp r1, #0
    bne 7f
    bl home_card_valid              @ readable and launchable
    cmp r0, #0
    beq 7f
    bl home_app_suspended           @ a game or app is still open behind HOME
    cmp r0, #0
    bne 7f
    ldr r0, [r6, #8]
    ldr r1, [r6, #12]
    ldr r2, [r5, #CARD]
    ldr r3, [r5, #(CARD + 4)]
    cmp r0, r2
    cmpeq r1, r3
    beq 5f                          @ the same one was never seen out (waking up, for example)
    bl home_card_list
    bl home_card_location           @ r0 = folder in bits 0-7, position in bits 16-31
    mov r6, r0
    add r1, r4, #0x1100
    ldrsb r2, [r1, #0x70]           @ current folder
    sxtb r3, r6
    cmp r2, r3
    bne 7f                          @ a folder is open: leave it alone
    ldrb r0, [r5, #CHECKED]
    cmp r0, #0
    bne 3f
    bl sloth_disabled
    cmp r0, #0
    bne 5f                          @ turned off in the SlothSlot app
    mov r0, #1
    strb r0, [r5, #CHECKED]
3:  add r1, r4, #0x1100
    ldrsh r2, [r1, #0x78]           @ selected tile
    asr r3, r6, #16
    cmp r2, r3
    beq 4f
    mov r0, r4                      @ buttons moved the cursor: put it back on the cartridge the
    mov r1, r6                      @ way stock HOME does on insertion, then confirm. Held or
    mov r2, #1                      @ pressed buttons never block the launch.
    mov r3, #0
    bl home_select_tile
4:  sub sp, sp, #8                  @ fifth argument on the stack, keeps 8-byte alignment
    mov r0, #0
    str r0, [sp]
    mov r1, r0
    mov r2, r0
    mov r3, r0
    mov r0, r4
    bl home_confirm_tile            @ exactly what the A button runs on the selected tile
    add sp, sp, #8
    cmp r0, #0
    bne 8f                          @ launching
    add r0, r4, #0x3a00             @ refused. No action started: the tile is still loading, so
    ldrb r0, [r0, #0x80]            @ try again next frame. Else HOME does something first (a new
    cmp r0, #0                      @ cartridge's tile is unwrapped): try once more after it.
    beq 7f
    ldrb r0, [r5, #TRIED]
    cmp r0, #0
    bne 8f
    mov r0, #1
    strb r0, [r5, #TRIED]
    b 9f

5:  mov r0, #0                      @ give up on this insertion
    strb r0, [r5, #PENDING]
6:  bl home_card_valid              @ nothing waiting: note which cartridge is in
    cmp r0, #0
    ldrne r6, =RECORD
    ldrne r0, [r6, #8]
    ldrne r1, [r6, #12]
    mvneq r0, #0
    mvneq r1, #0
    str r0, [r5, #CARD]
    str r1, [r5, #(CARD + 4)]
    mov r0, #1
    strb r0, [r5, #READY]
7:  pop {r1, r2, r3, r5, r6, lr}
    ldr r0, =0x3fd4
    bx lr

8:  mov r0, #0
    strb r0, [r5, #PENDING]
9:  pop {r1, r2, r3, r5, r6, lr}
    add sp, sp, #0x24               @ return 0 from the frame update, like the stock 0x47/0x48 actions
    mov r0, #0
    pop {r4, r5, r6, r7, r8, r9, r10, r11, pc}

@ r0 = 1 if /3ds/SlothSlot/disabled exists on the SD. One FS:OpenFileDirectly on HOME's own
@ fs:USER session (HOME has Direct SDMC access). Any error counts as "not disabled".
sloth_disabled:
    push {r4, lr}
    mrc p15, 0, r4, c13, c0, 3      @ thread local storage
    add r4, r4, #0x80               @ IPC command buffer
    ldr r0, =0x08030204             @ OpenFileDirectly
    str r0, [r4]
    mov r0, #0
    str r0, [r4, #4]                @ transaction
    str r0, [r4, #32]               @ attributes
    mov r0, #9
    str r0, [r4, #8]                @ ARCHIVE_SDMC
    mov r0, #1
    str r0, [r4, #12]               @ archive path: PATH_EMPTY
    str r0, [r4, #16]               @ size 1
    str r0, [r4, #28]               @ FS_OPEN_READ
    mov r0, #3
    str r0, [r4, #20]               @ file path: PATH_ASCII
    mov r0, #PATH_LEN
    str r0, [r4, #24]
    ldr r0, =((1 << 14) | 0x802)
    str r0, [r4, #36]
    adr r0, off_empty
    str r0, [r4, #40]
    ldr r0, =((PATH_LEN << 14) | 2)
    str r0, [r4, #44]
    adr r0, off_path
    str r0, [r4, #48]
    ldr r0, =FS_SESSION
    ldr r0, [r0, #0x10]
    svc 0x32                        @ SendSyncRequest
    cmp r0, #0
    blt 5f
    ldr r0, [r4, #4]
    cmp r0, #0
    bne 5f                          @ not found (or any other error): enabled
    ldr r0, [r4, #12]
    svc 0x23                        @ CloseHandle
    mov r0, #1
    pop {r4, pc}
5:  mov r0, #0
    pop {r4, pc}

off_empty:
    .byte 0
off_path:
    .asciz "/3ds/SlothSlot/disabled"
off_path_end:
    .if (off_path_end - off_path) != PATH_LEN
    .error "PATH_LEN does not match the path"
    .endif
    .align 2

    .pool
