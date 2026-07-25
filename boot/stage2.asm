; SPDX-License-Identifier: MIT
; AeonKernel — boot/stage2.asm
; Stage 2: Real mode → Protected mode → Long mode transition
;
; Design note (Intel SDM Vol.3 §4.5, §9.8.5, §5.1.3):
; To enter 64-bit long mode: (1) disable interrupts, (2) set up GDT with
; a 64-bit code segment, (3) LGDT, (4) set CR0.PE for protected mode,
; (5) far-jump to flush pipeline, (6) enable PAE via CR4.PAE, (7) load
; PML4 into CR3, (8) set EFER.LME via MSR 0xC0000080, (9) set CR0.PG
; to enable paging — activating long mode. Then far-jump to 64-bit CS.
;
; Stage 2 is loaded by MBR at physical address 0x8000 (segment 0x0800,
; offset 0x0000). It receives E820 data at fixed low-memory addresses:
; 0x0400 (count) and 0x0200 (buffer). After transitioning to long mode,
; it passes these to the kernel via RSI/RDI.
;
; IMPORTANT: All subroutine code (build_gdt, build_page_tables) must be
; in the [bits 16] section because they are called before any mode
; transition. NASM assembles code based on the current [bits] directive
; at the point where the code appears in the source file, NOT based on
; where it's called from.
;
; CRITICAL: Because this file uses [org 0x0000] and is loaded at segment
; 0x0800 (phys 0x8000), all label values are offsets within the segment.
; In real mode with DS=0x0800, [label] resolves to physical 0x8000+offset.
; In protected/long mode with flat GDT (base=0), far jump offsets must be
; physical addresses, so we add LOAD_PHYS (0x8000) to far jump targets.
;
; Page table design (M0):
;   PML4[0]   → PDPT → PD: identity map first 4 MB
;   PML4[511] → PDPT → PD: higher-half map first 4 MB (same PDPT/PD)
;   Both mappings cover the same physical memory at different virtual bases:
;     Identity: 0x00000000 → phys 0x0       (first 2 MB)
;     Identity: 0x00200000 → phys 0x200000  (second 2 MB)
;     HH base:  0xFFFFFFFF80000000 → phys 0x0  (first 2 MB)
;     HH base:  0xFFFFFFFF80200000 → phys 0x200000 (second 2 MB)
;
;   The kernel is linked at KERNEL_VIRT = 0xFFFFFFFF80010000, which maps
;   to physical 0x10000 (offset 0x10000 within the first 2 MB page).
;   This is the same design pattern Linux uses for higher-half kernels:
;   the kernel virtual address is offset from the 2 MB page boundary by
;   the kernel's physical address within that page.

[bits 16]
[org 0x0000]                   ; Loaded at 0x0800:0x0000 = phys 0x8000

; ── Constants ──────────────────────────────────────────────────────────────────
GDT_ADDR        equ 0x0600     ; GDT stored at phys 0x0600 (safe low-memory)
PML4_ADDR       equ 0x7000     ; PML4 table at phys 0x7000 (4 KB aligned)
PDPT_ADDR       equ 0x6000     ; PDPT at phys 0x6000 (4 KB aligned, shared)
PD_ADDR         equ 0x5000     ; PD at phys 0x5000 (4 KB aligned, shared)
KERNEL_PHYS     equ 0x10000    ; Kernel physical load address
KERNEL_VIRT     equ 0xFFFFFFFF80010000  ; Higher-half virtual base (phys offset 0x10000)
LOAD_PHYS       equ 0x8000     ; Physical address where Stage 2 is loaded
E820_COUNT_ADDR equ 0x0400     ; Where MBR stored the E820 entry count
E820_PTR_VAL    equ 0x0200     ; E820 buffer physical address (identity-mapped)
COM1_PORT       equ 0x03F8     ; First serial port, useful in QEMU -nographic

    jmp stage2_entry

; ── Subroutines (must be in [bits 16] section!) ────────────────────────────────

; Build GDT: 4 entries at physical GDT_ADDR (0x0600)
; null, 32-bit code (D=1), 32-bit data, 64-bit code (L=1, D=0)
build_gdt:
    push ax
    push es
    xor ax, ax
    mov es, ax                  ; ES = 0 for physical addressing

    ; Null descriptor (index 0)
    mov dword [es:GDT_ADDR + 0x00], 0x00000000
    mov dword [es:GDT_ADDR + 0x04], 0x00000000

    ; 32-bit code descriptor (index 1, selector 0x08)
    ; Access: 0x9A (P=1, DPL=0, S=1, Type=0xA execute/read)
    ; Flags+Limit_hi: 0xCF (G=1, D=1, L=0, Limit_hi=0xF)
    mov dword [es:GDT_ADDR + 0x08], 0x0000FFFF
    mov dword [es:GDT_ADDR + 0x0C], 0x00CF9A00

    ; 32-bit data descriptor (index 2, selector 0x10)
    ; Access: 0x92 (P=1, DPL=0, S=1, Type=0x2 read/write)
    mov dword [es:GDT_ADDR + 0x10], 0x0000FFFF
    mov dword [es:GDT_ADDR + 0x14], 0x00CF9200

    ; 64-bit code descriptor (index 3, selector 0x18)
    ; Intel SDM Vol.3 §3.4.5: L=1, D=0 for 64-bit code segments
    ; Access: 0x9A, Flags: 0xAF (G=1, D=0, L=1, Limit_hi=0xF)
    mov dword [es:GDT_ADDR + 0x18], 0x0000FFFF
    mov dword [es:GDT_ADDR + 0x1C], 0x00AF9A00

    pop es
    pop ax
    ret

; Build page tables: identity map + higher-half via 2 MB pages
; PML4[0]   → PDPT → PD: identity map (first 4 MB)
; PML4[511] → PDPT → PD: higher-half map (same physical memory)
; This is the simplest correct setup: both virtual bases map identical
; physical regions, so the kernel can access VGA (0xB8000) via identity
; mapping and its own code via higher-half mapping.
build_page_tables:
    push ax
    push cx
    push di
    push es
    xor ax, ax
    mov es, ax                  ; ES = 0 for physical addressing

    ; Zero out PML4 (4 KB at 0x7000)
    mov di, PML4_ADDR
    mov cx, 4096 / 2            ; 2048 words = 4 KB
    xor ax, ax
    rep stosw

    ; Zero out PDPT (4 KB at 0x6000)
    mov di, PDPT_ADDR
    mov cx, 4096 / 2
    xor ax, ax
    rep stosw

    ; Zero out PD (4 KB at 0x5000)
    mov di, PD_ADDR
    mov cx, 4096 / 2
    xor ax, ax
    rep stosw

    ; PML4[0] → PDPT (identity map)
    mov dword [es:PML4_ADDR + 0x00], PDPT_ADDR + 0x03  ; Present + Write
    mov dword [es:PML4_ADDR + 0x04], 0x00000000

    ; PML4[511] → PDPT (higher-half map at KERNEL_VIRT region)
    ; PML4 index 511: offset = 511 * 8 = 0xFF8
    ; Virtual 0xFFFFFFFF80000000 has PML4 index 511 (bits 47-39 = all 1s)
    mov dword [es:PML4_ADDR + 0xFF8], PDPT_ADDR + 0x03
    mov dword [es:PML4_ADDR + 0xFFC], 0x00000000

    ; PDPT[0] → PD (shared between identity and higher-half)
    mov dword [es:PDPT_ADDR + 0x00], PD_ADDR + 0x03
    mov dword [es:PDPT_ADDR + 0x04], 0x00000000
    ; Identity addresses use PDPT index 0, but the kernel virtual base
; uses PML4 index 511 and PDPT index 510.
mov dword [es:PDPT_ADDR + 0xFF0], PD_ADDR + 0x03
mov dword [es:PDPT_ADDR + 0xFF4], 0x00000000

    ; PD[0] → 2 MB page at phys 0x0 (identity mapped)
    ; Present=1, Write=1, PS=1 (2 MB page) → flags = 0x83
    ; Covers physical 0x0 to 0x1FFFFF: VGA (0xB8000), E820, kernel (0x10000)
    mov dword [es:PD_ADDR + 0x00], 0x00000083
    mov dword [es:PD_ADDR + 0x04], 0x00000000

    ; PD[1] → 2 MB page at phys 0x200000 (identity mapped, second 2 MB)
    mov dword [es:PD_ADDR + 0x08], 0x200083
    mov dword [es:PD_ADDR + 0x0C], 0x00000000

    pop es
    pop di
    pop cx
    pop ax
    ret

; ── Early serial debug output ─────────────────────────────────────────────────
; These helpers keep Stage 2 progress visible in QEMU -nographic before the
; kernel's C serial driver is available.
serial_init16:
    mov dx, COM1_PORT + 1
    xor al, al
    out dx, al                  ; Disable interrupts
    mov dx, COM1_PORT + 3
    mov al, 0x80
    out dx, al                  ; Enable DLAB
    mov dx, COM1_PORT + 0
    mov al, 0x01
    out dx, al                  ; Divisor low byte: 115200 baud
    mov dx, COM1_PORT + 1
    xor al, al
    out dx, al                  ; Divisor high byte
    mov dx, COM1_PORT + 3
    mov al, 0x03
    out dx, al                  ; 8-N-1, DLAB off
    mov dx, COM1_PORT + 2
    mov al, 0xC7
    out dx, al                  ; Enable FIFO, clear TX/RX
    mov dx, COM1_PORT + 4
    mov al, 0x0B
    out dx, al                  ; DTR + RTS + OUT2
    ret

serial_putchar16:
    push ax
    push dx
    cmp al, 10
    jne .wait_lf_done
    mov dx, COM1_PORT + 5
.wait_cr:
    in al, dx
    test al, 0x20
    jz .wait_cr
    mov dx, COM1_PORT + 0
    mov al, 13
    out dx, al
    pop dx
    pop ax
    push ax
    push dx
.wait_lf_done:
    mov ah, al
    mov dx, COM1_PORT + 5
.wait_tx:
    in al, dx
    test al, 0x20
    jz .wait_tx
    mov dx, COM1_PORT + 0
    mov al, ah
    out dx, al
    pop dx
    pop ax
    ret

serial_puts16:
    lodsb
    test al, al
    jz .done
    call serial_putchar16
    jmp serial_puts16
.done:
    ret

; ── GDT descriptor (for LGDT instruction) ──────────────────────────────────────
; Must be in [bits 16] section — accessed before protected mode transition.
; With DS = 0x0800 (our segment), [gdt_descriptor] resolves to
; physical 0x8000 + offset, which is where this data actually lives.
gdt_descriptor:
    dw 0x1F                     ; Limit: 4 entries * 8 bytes - 1 = 31
    dd GDT_ADDR                 ; Base address (physical 0x0600)

; ── Entry from MBR ─────────────────────────────────────────────────────────────
; MBR jumps to 0x0800:0x0000 = physical 0x8000.
; CS = 0x0800 at entry. We set DS = 0x0800 so label references resolve
; correctly in real mode, and ES = 0 so we can write to specific physical
; addresses (GDT at 0x0600, page tables at 0x5000-0x7000).
stage2_entry:
    cli                         ; No interrupts during transition

    ; Set up segments
    mov ax, 0x0800
    mov ds, ax                  ; DS = our segment (label refs resolve correctly)
    xor ax, ax
    mov es, ax                  ; ES = 0 for physical addressing
    mov ax, 0x6000
    mov ss, ax
    xor sp, sp                  ; Stack top at 0x6000:0 = phys 0x60000

    call serial_init16
    mov si, msg_s2_start
    call serial_puts16

    ; ── Copy kernel from 0xA000 to 0x10000 ────────────────────────────────────────
    ; MBR loaded everything at 0x8000 as one block. Stage 2 is 8 KB (0x8000–0xA000).
    ; Kernel binary starts at 0xA000 — copy to 0x10000 (linker AT() address).
    ; Source: 0x0A00:0x0000 = phys 0xA000
    ; Dest:   0x1000:0x0000 = phys 0x10000
    ; We copy up to 56 KB (0x7000 words) — maximum space before page table at 0x5000.
    ; TODO: Add kernel size header for exact copy instead of fixed maximum.
    push ds                     ; Save DS (0x0800)
    mov si, msg_s2_copy
    call serial_puts16
    push es                     ; Save ES (0x0000)
    mov ax, 0x0A00
    mov ds, ax                  ; DS:SI = 0x0A00:0x0000 = phys 0xA000
    mov ax, 0x1000
    mov es, ax                  ; ES:DI = 0x1000:0x0000 = phys 0x10000
    xor si, si
    xor di, di
    mov cx, 0x7000              ; 56 KB / 2 = 28672 words (max safe size)
    rep movsw
    pop es                      ; Restore ES = 0
    pop ds                      ; Restore DS = 0x0800
    mov si, msg_s2_copy_done
    call serial_puts16

    ; ── Build GDT and page tables ─────────────────────────────────────────────────
    ; ES = 0, so build_gdt/build_page_tables can write to physical addresses
    mov si, msg_s2_gdt
    call serial_puts16
    call build_gdt
    mov si, msg_s2_paging
    call serial_puts16
    call build_page_tables

    ; ── Enter protected mode (Intel SDM Vol.3 §9.8.1) ────────────────────────────
    ; DS = 0x0800, so [gdt_descriptor] = 0x0800:offset = phys 0x8000+offset ✓
    mov si, msg_s2_pm
    call serial_puts16
    lgdt [gdt_descriptor]

    mov eax, cr0
    or eax, 0x00000001          ; CR0.PE = 1
    mov cr0, eax

    ; Far jump to flush pipeline and enter 32-bit protected mode.
    ; In protected mode with flat GDT (base=0), the offset must be a
    ; physical address. pm_entry is at physical LOAD_PHYS + label_offset.
    jmp dword 0x08:pm_entry + LOAD_PHYS

; ── 32-bit Protected Mode ──────────────────────────────────────────────────────
[bits 32]
pm_entry:
    mov ax, 0x10               ; Selector 0x10 = data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x70000           ; Stack in safe low-memory area (identity-mapped)

    mov esi, msg_s2_pm_ok + LOAD_PHYS
    call serial_puts32

    ; Enable PAE (CR4 bit 5) — required for 64-bit page tables
    mov esi, msg_s2_pae + LOAD_PHYS
    call serial_puts32
    mov eax, cr4
    or eax, 0x00000020
    mov cr4, eax

    ; Load PML4 into CR3 — points CPU to our page table hierarchy
    mov esi, msg_s2_cr3 + LOAD_PHYS
    call serial_puts32
    mov eax, PML4_ADDR         ; PML4 at phys 0x7000
    mov cr3, eax

    ; Set EFER.LME (MSR 0xC0000080, bit 8) — enables long mode
    mov esi, msg_s2_efer + LOAD_PHYS
    call serial_puts32
    mov ecx, 0xC0000080
    rdmsr
    or eax, 0x00000100
    wrmsr

    ; Enable paging → activates long mode (CR0 bit 31)
    ; After this instruction, the CPU is in compatibility mode (sub-mode
    ; of long mode, still using 32-bit default operand size).
    mov esi, msg_s2_lm + LOAD_PHYS
    call serial_puts32
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax

    ; Far jump to 64-bit code segment (selector 0x18).
    ; lm_entry is at physical LOAD_PHYS + label_offset.
    ; After this jump, the CPU is in full 64-bit long mode.
    jmp 0x18:lm_entry + LOAD_PHYS

serial_putchar32:
    push eax
    push edx
    cmp al, 10
    jne .wait_lf_done
    mov dx, COM1_PORT + 5
.wait_cr:
    in al, dx
    test al, 0x20
    jz .wait_cr
    mov dx, COM1_PORT + 0
    mov al, 13
    out dx, al
    pop edx
    pop eax
    push eax
    push edx
.wait_lf_done:
    mov ah, al
    mov dx, COM1_PORT + 5
.wait_tx:
    in al, dx
    test al, 0x20
    jz .wait_tx
    mov dx, COM1_PORT + 0
    mov al, ah
    out dx, al
    pop edx
    pop eax
    ret

serial_puts32:
    lodsb
    test al, al
    jz .done
    call serial_putchar32
    jmp serial_puts32
.done:
    ret

; ── 64-bit Long Mode ───────────────────────────────────────────────────────────
[bits 64]
lm_entry:
    ; Set up 64-bit data segments
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Stack in identity-mapped low memory (0x70000, within first 2 MB)
    mov rsp, 0x70000

    mov rsi, msg_s2_lm_ok + LOAD_PHYS
    call serial_puts64

    ; Jump to kernel entry point at KERNEL_VIRT
    ; KERNEL_VIRT = 0xFFFFFFFF80010000 maps to physical 0x10000
    ; (offset 0x10000 within the first 2 MB higher-half page)
    mov rsi, msg_s2_kernel + LOAD_PHYS
    call serial_puts64

    ; Pass E820 data to kernel via System V AMD64 calling convention:
    ;   RDI = pointer to E820 entries buffer (identity-mapped phys addr)
    ;   RSI = number of E820 entries
    ; In 64-bit mode, use absolute addressing via mov to register then indirect
    mov rax, E820_COUNT_ADDR
    movzx esi, word [rax]           ; E820 count at phys 0x0400
    mov edi, dword [rax + 2]        ; E820 buffer ptr at phys 0x0402 (32-bit)

    ; Debug: print E820 info before jumping
    mov rsi, msg_s2_e820_info + LOAD_PHYS
    call serial_puts64
    movzx eax, si                          ; Print actual count (in RSI)
    call serial_put_hex64
    mov rsi, msg_s2_e820_ptr + LOAD_PHYS
    call serial_puts64
    mov rax, rdi                          ; Print actual pointer (in RDI)
    call serial_put_hex64
    mov rsi, msg_newline64 + LOAD_PHYS
    call serial_puts64

    mov rax, KERNEL_VIRT
    jmp rax

serial_putchar64:
    push rax
    push rdx
    cmp al, 10
    jne .wait_lf_done
    mov dx, COM1_PORT + 5
.wait_cr:
    in al, dx
    test al, 0x20
    jz .wait_cr
    mov dx, COM1_PORT + 0
    mov al, 13
    out dx, al
    pop rdx
    pop rax
    push rax
    push rdx
.wait_lf_done:
    mov ah, al
    mov dx, COM1_PORT + 5
.wait_tx:
    in al, dx
    test al, 0x20
    jz .wait_tx
    mov dx, COM1_PORT + 0
    mov al, ah
    out dx, al
    pop rdx
    pop rax
    ret

serial_puts64:
    lodsb
    test al, al
    jz .done
    call serial_putchar64
    jmp serial_puts64
.done:
    ret

; ── Print 64-bit hex value (RAX = value) ───────────────────────────────────────
serial_put_hex64:
    push rcx
    push rax
    push rdx
    mov rcx, 16
.hex_loop64:
    rol rax, 4
    mov dl, al
    and dl, 0x0F
    cmp dl, 10
    jb .digit64
    add dl, 7
.digit64:
    add dl, '0'
    mov ah, dl
    mov dx, COM1_PORT + 5
.wait_tx64:
    in al, dx
    test al, 0x20
    jz .wait_tx64
    mov dx, COM1_PORT + 0
    mov al, ah
    out dx, al
    loop .hex_loop64
    pop rdx
    pop rax
    pop rcx
    ret

msg_s2_start:       db "[S2] Entry point (16-bit real mode)", 10, 0
msg_s2_copy:        db "[S2] Copying kernel 0xA000->0x10000", 10, 0
msg_s2_copy_done:   db "[S2] Kernel copy OK", 10, 0
msg_s2_gdt:         db "[S2] Building GDT at 0x0600", 10, 0
msg_s2_paging:      db "[S2] Building page tables (PML4@0x7000)", 10, 0
msg_s2_pm:          db "[S2] Entering protected mode...", 10, 0
msg_s2_pm_ok:       db "[S2] Protected mode OK (32-bit)", 10, 0
msg_s2_pae:         db "[S2] Enabling PAE", 10, 0
msg_s2_cr3:         db "[S2] Loading CR3 (PML4@0x7000)", 10, 0
msg_s2_efer:        db "[S2] Setting EFER.LME", 10, 0
msg_s2_lm:          db "[S2] Enabling paging (entering long mode)...", 10, 0
msg_s2_lm_ok:       db "[S2] Long mode OK (64-bit)", 10, 0
msg_s2_kernel:      db "[S2] Jumping to kernel at 0xFFFFFFFF80010000", 10, 0
msg_s2_e820_info:    db "[S2] E820: count=", 0
msg_s2_e820_ptr:     db " ptr=0x", 0
msg_newline64:       db 10, 0
