; SPDX-License-Identifier: MIT
; AeonKernel — boot/mbr.asm
; Stage 1: 512-byte MBR bootloader (16-bit real mode)
;
; Design note (Intel SDM Vol.3 §2.1, §9.8):
; After BIOS POST, the CPU is in real mode (16-bit, CS:IP = 0x0000:0x7C00).
; The MBR must: (1) set up segments and stack, (2) query E820 memory map via
; INT 0x15, (3) load Stage 2 sectors from disk via INT 0x13, (4) pass E820
; data to Stage 2, (5) jump to Stage 2 at its load address.
; Total size including boot signature must be exactly 512 bytes.
;
; M0 layout on disk:
;   Sector 0 (LBA 0): MBR (this file, 512 bytes)
;   Sectors 1–17 (LBA 1–17): Stage 2 loader + kernel binary
;   Stage 2 is loaded at segment 0x0800 (phys 0x8000)
;   Kernel is loaded at segment 0x1000 (phys 0x10000)
;   MBR reads all sectors at once to 0x8000, then Stage 2
;   copies the kernel portion to 0x10000 during setup.

[bits 16]
[org 0x7C00]

; ── Constants ──────────────────────────────────────────────────────────────────
STAGE2_START_LBA equ 1          ; Stage 2 starts at LBA 1 (right after MBR)
TOTAL_BOOT_SECS  equ 64         ; Total sectors to load: Stage 2 + kernel (32 KB)
                                  ; This is enough for M0's small kernel
STAGE2_LOAD_SEG  equ 0x0800     ; Stage 2 loaded at phys 0x8000 (segment 0x0800)
STAGE2_SIZE      equ 0x2000     ; Stage 2 is 8 KB (4 sectors from LBA 1-4)
KERNEL_PHYS      equ 0x10000    ; Kernel physical load address
E820_BUFFER      equ 0x0200     ; E820 entries stored at 0x0200 (below MBR)
E820_MAX_ENTRIES equ 20         ; Max E820 entries we can store (20*24=480 bytes)

; ── Entry point ────────────────────────────────────────────────────────────────
start:
    cli                         ; Disable interrupts during setup
    xor ax, ax
    mov ds, ax                  ; DS = 0
    mov es, ax                  ; ES = 0
    mov ss, ax                  ; SS = 0
    mov sp, 0x7C00              ; Stack grows down from load address
    sti                         ; Re-enable interrupts

    ; ── Save boot drive number ──────────────────────────────────────────────────
    mov [boot_drive], dl

    ; ── Debug: MBR entry point ──────────────────────────────────────────────────
    mov si, msg_mbr_start
    call print_string

    ; ── Query E820 memory map ───────────────────────────────────────────────────
    mov si, msg_e820_start
    call print_string
    call query_e820

    ; ── Debug: E820 done, print count ─────────────────────────────────────────────
    mov si, msg_e820_count
    call print_string
    mov ax, [e820_count]
    call print_hex
    mov si, msg_e820_done
    call print_string

    ; ── Load Stage 2 + kernel from disk ─────────────────────────────────────────
    ; Load all boot sectors starting at LBA 1 to segment 0x0800 (phys 0x8000).
    ; Stage 2 will later copy the kernel portion to 0x10000.
    mov si, msg_disk_start
    call print_string
    call load_boot_blocks
    mov si, msg_disk_done
    call print_string

    ; ── Prepare E820 data for Stage 2 ───────────────────────────────────────────
    ; Store e820_count and buffer pointer at a fixed location Stage 2 can find
    mov ax, [e820_count]
    mov [0x0400], ax            ; e820_count at 0x0400 (word)
    mov eax, E820_BUFFER
    mov [0x0402], eax          ; e820_buffer_ptr at 0x0402 (dword)

    ; ── Jump to Stage 2 ─────────────────────────────────────────────────────────
    mov si, msg_stage2_jump
    call print_string
    jmp STAGE2_LOAD_SEG:0x0000  ; Jump to Stage 2 at 0x0800:0000 = phys 0x8000

; ── E820 memory map query ──────────────────────────────────────────────────────
query_e820:
    xor ebx, ebx                ; Continuation value — must be 0 on first call
    mov di, E820_BUFFER         ; DI = output buffer pointer
    mov word [e820_count], 0    ; Reset entry count

.e820_loop:
    mov eax, 0xE820             ; Function number
    mov ecx, 24                 ; Entry size = 24 bytes (with ACPI attrs)
    mov edx, 0x534D             ; 'SM' signature
    int 0x15

    jc .e820_done               ; CF set = error or end of list
    cmp eax, 0x534D             ; Verify 'SM' returned (some BIOSes)
    jne .e820_done

    ; Advance DI by 24 bytes for next entry
    add di, 24
    inc word [e820_count]

    ; Check if EBX == 0 (end of list)
    test ebx, ebx
    jz .e820_done

    ; Safety: don't overflow our buffer
    cmp word [e820_count], E820_MAX_ENTRIES
    jge .e820_done

    jmp .e820_loop

.e820_done:
    ret

; ── Load boot blocks using extended INT 0x13 ───────────────────────────────────
load_boot_blocks:
    ; ── Check if LBA read is supported ──────────────────────────────────────────
    mov ah, 0x41                ; INT 0x13, AH=0x41 — Check Extensions Present
    mov dl, [boot_drive]
    mov bx, 0x55AA             ; Extension check signature
    int 0x13
    jc .load_chs               ; Not supported — fall back to CHS

    ; ── LBA read (AH=0x42) — load all boot sectors ─────────────────────────────
    ; Build Disk Address Packet (DAP) on the stack (16 bytes total).
    ; Read TOTAL_BOOT_SECS sectors starting at STAGE2_START_LBA to STAGE2_LOAD_SEG:0
    ; INT 0x13 AH=0x42 DAP format (16 bytes):
    ;   bytes 0-1:   DAP size (0x10)
    ;   bytes 2-3:   number of sectors
    ;   bytes 4-5:   buffer offset
    ;   bytes 6-7:   buffer segment
    ;   bytes 8-15:  starting LBA (64-bit, little-endian)
    push word 0x0000            ; LBA bits 48-63 (upper word of upper DWORD)
    push word 0x0000            ; LBA bits 32-47 (lower word of upper DWORD)
    push word 0x0000            ; LBA bits 16-31 (upper word of lower DWORD)
    push word STAGE2_START_LBA  ; LBA bits 0-15  (lower word of lower DWORD)
    push word STAGE2_LOAD_SEG  ; Buffer segment
    push word 0x0000            ; Buffer offset
    push word TOTAL_BOOT_SECS   ; Number of sectors
    push word 0x0010            ; DAP size = 16 bytes

    mov ah, 0x42                ; Extended Read
    mov dl, [boot_drive]
    mov si, sp                  ; SI = pointer to DAP
    int 0x13

    ; Clean up DAP (8 words = 16 bytes)
    pop ax
    pop ax
    pop ax
    pop ax
    pop ax
    pop ax
    pop ax
    pop ax

    jnc .load_done              ; Success

.load_chs:
    ; ── CHS read (AH=0x02) — fallback ──────────────────────────────────────────
    ; For raw images QEMU uses CHS geometry: heads=16, sectors/track=63
    ; LBA→CHS: C=lba/(H*S), H=(lba/S)%H, S=(lba%S)+1
    ; For LBA 1 with H=16, S=63: C=0, H=0, S=2
    mov ax, STAGE2_LOAD_SEG
    mov es, ax                  ; ES = 0x0800
    xor bx, bx                  ; ES:BX = 0x0800:0x0000 = phys 0x8000
    mov ah, 0x02                ; Read Sectors
    mov al, TOTAL_BOOT_SECS     ; Number of sectors
    mov ch, 0                   ; Cylinder 0
    mov cl, 2                   ; Sector 2 (1-based: LBA 1 → CHS sector 2)
    mov dh, 0                   ; Head 0
    mov dl, [boot_drive]        ; Drive
    int 0x13
    jc .load_error

.load_done:
    ret

.load_error:
    mov si, err_msg
    call print_string
    cli
    hlt
    jmp .load_error

; ── Print string (SI = pointer to null-terminated string) ──────────────────────
print_string:
    lodsb
    test al, al
    jz .print_done
    mov ah, 0x0E                ; INT 0x10, AH=0x0E — Teletype Output
    int 0x10
    jmp print_string
.print_done:
    ret

; ── Print hex byte (AL = value) ───────────────────────────────────────────────────
print_hex:
    push ax
    push cx
    mov cx, 4
.hex_loop:
    rol ax, 4
    mov dl, al
    and dl, 0x0F
    cmp dl, 10
    jb .digit
    add dl, 7
.digit:
    add dl, '0'
    mov ah, 0x0E
    int 0x10
    loop .hex_loop
    pop cx
    pop ax
    ret

; ── Data ───────────────────────────────────────────────────────────────────────
boot_drive:   db 0
e820_count:   dw 0
msg_mbr_start:    db "[MBR] start", 13, 10, 0
msg_e820_start:   db "[MBR] E820", 13, 10, 0
msg_e820_count:   db "[MBR] count=", 0
msg_e820_done:    db " ok", 13, 10, 0
msg_disk_start:   db "[MBR] disk", 13, 10, 0
msg_disk_done:    db "[MBR] disk ok", 13, 10, 0
msg_stage2_jump:  db "[MBR] Stage2", 13, 10, 0
err_msg:      db "[MBR] disk err", 0

; ── Pad to 510 bytes and write boot signature ──────────────────────────────────
times 510 - ($ - $$) db 0
dw 0xAA55
