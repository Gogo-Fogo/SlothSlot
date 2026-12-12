@ SlothSlot HOME Menu patch, USA HOME Menu 0004003000008F02 v30720 (11.17).
@ When a card is inserted at an idle HOME Menu, stock code moves the cursor to the card tile.
@ This adds: after a short delay, confirm the selected tile the same way the A button does
@ (FUN_001d8c10(menu, 0, 0, 0, 0), as the frame update itself calls it at 0x2969bc).
@ All HOME addresses come from build_home_patch.py (--defsym), see the research notes.

    .arm
    .section .text
    .global sloth_arm, sloth_empty, sloth_idle

    .equ VARS, 0x382F00            @ unused tail of the last .bss page
    .equ SEEN_EMPTY, 0             @ u8: slot seen empty since the last arm
    .equ PENDING, 1                @ u8: launch countdown running
    .equ ARM_TICK, 4               @ u32: system tick when armed
    .equ DELAY, 160867113          @ 0.6 s at 268111856 Hz
    .equ TIMEOUT, 670279640        @ 2.5 s
    .equ PATH_LEN, 24              @ "/3ds/SlothSlot/disabled" with its NUL
    .equ FS_SESSION, 0x32EFC8       @ HOME's fs:USER session object, handle at +0x10

@ Hook B, card-removed branch. Only ip is used; every other register and the flags are kept.
sloth_empty:
    push {r0}
    ldr ip, =VARS
    mov r0, #1
    strb r0, [ip, #SEEN_EMPTY]
    mov r0, #0
    strb r0, [ip, #PENDING]
    pop {r0}
    bx lr

@ Hook A, just after stock HOME moved the cursor to a newly inserted card. r0-r3 are dead here.
sloth_arm:
    ldr ip, =VARS
    ldrb r0, [ip, #SEEN_EMPTY]
    cmp r0, #0
    bxeq lr                         @ card was already in when HOME started: never auto-launch
    mov r0, #0
    strb r0, [ip, #SEEN_EMPTY]
    push {r4, lr}
    bl sloth_disabled
    pop {r4, lr}
    cmp r0, #0
    bxne lr                         @ turned off in the SlothSlot app
    svc 0x28                        @ GetSystemTick -> r0 (low word)
    ldr ip, =VARS
    str r0, [ip, #ARM_TICK]
    mov r0, #1
    strb r0, [ip, #PENDING]
    bx lr

@ Hook C, replaces "ldr r0, =0x3fd4" in the idle-only block of the menu frame update
@ (menu in r4, menu action is 0). Must leave r0 = 0x3fd4 when it does not fire.
sloth_idle:
    ldr ip, =VARS
    ldrb r0, [ip, #PENDING]
    cmp r0, #0
    beq 3f
    push {r1, r2, r3, r5, r6, lr}
    svc 0x28
    ldr ip, =VARS
    ldr r1, [ip, #ARM_TICK]
    sub r5, r0, r1                  @ elapsed ticks
    ldr r0, =TIMEOUT
    cmp r5, r0
    bhi 1f                          @ took too long (something else happened): give up
    add r0, r4, #0x3a00
    ldrb r1, [r0, #0x86]            @ fade or transition running
    cmp r1, #0
    bne 2f
    ldrb r1, [r0, #0x87]
    cmp r1, #0
    bne 2f
    ldr r0, =DELAY
    cmp r5, r0
    blo 2f
    bl home_card_valid              @ card still present and launchable
    cmp r0, #0
    beq 1f
    bl home_card_list
    bl home_card_location           @ r0 = folder in bits 0-7, position in bits 16-31
    mov r6, r0
    add r1, r4, #0x1100
    ldrsb r2, [r1, #0x70]           @ current folder
    sxtb r3, r6
    cmp r2, r3
    bne 1f                          @ a folder is open: leave it alone
    ldrsh r2, [r1, #0x78]           @ selected tile
    asr r3, r6, #16
    cmp r2, r3
    beq 4f
    mov r0, r4                      @ buttons moved the cursor: put it back on the card the same
    mov r1, r6                      @ way stock HOME does on insertion, then confirm. Held or
    mov r2, #1                      @ pressed buttons never block the launch.
    mov r3, #0
    bl home_select_tile
4:
    ldr ip, =VARS
    mov r0, #0
    strb r0, [ip, #PENDING]
    sub sp, sp, #8                  @ fifth argument on the stack, keeps 8-byte alignment
    mov r0, #0
    str r0, [sp]
    mov r1, r0
    mov r2, r0
    mov r3, r0
    mov r0, r4
    bl home_confirm_tile            @ exactly what the A button runs on the selected tile
    add sp, sp, #8
    pop {r1, r2, r3, r5, r6, lr}
    add sp, sp, #0x24               @ return 0 from the frame update, like the stock 0x47/0x48 actions
    mov r0, #0
    pop {r4, r5, r6, r7, r8, r9, r10, r11, pc}
1:  ldr ip, =VARS
    mov r0, #0
    strb r0, [ip, #PENDING]
2:  pop {r1, r2, r3, r5, r6, lr}
3:  ldr r0, =0x3fd4
    bx lr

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
