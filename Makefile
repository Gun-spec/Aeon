# SPDX-License-Identifier: MIT
# AeonKernel — Makefile
# Build system using host gcc (freestanding), nasm, ld, objcopy, dd
#
# Targets:
#   make          — Compile kernel + assemble boot code, produce aeon.bin
#   make image    — Build raw disk image (aeon.img) from aeon.bin
#   make run      — Boot aeon.img in QEMU
#   make debug    — Boot in QEMU with GDB stub on port 1234
#   make test     — Smoke-test: boot, grep for "AeonKernel boot OK"
#   make clean    — Remove all build artifacts

# ── Toolchain ──────────────────────────────────────────────────────────────────
CC       = gcc
LD       = ld
NASM     = nasm
OBJCOPY  = objcopy
QEMU     = qemu-system-x86_64
DD       = dd

# ── Compiler flags (freestanding, no stdlib, strict warnings) ──────────────────
CFLAGS  = -ffreestanding -nostdlib -nostartfiles -std=gnu11 \
          -fno-stack-protector -fno-pie -mcmodel=kernel -m64 \
          -Wall -Wextra -Werror -Wpedantic \
          -mno-red-zone -mno-sse -mno-mmx -mno-sse2 \
          -Iinclude \
          -Wno-error=pedantic

# ── Assembler flags ────────────────────────────────────────────────────────────
NASMFLAGS = -f bin

# ── Linker flags ───────────────────────────────────────────────────────────────
LDFLAGS = -T linker.ld -nostdlib -z max-page-size=0x1000

# ── objcopy flags: strip ELF to raw binary ─────────────────────────────────────
OBJCOPYFLAGS = -O binary -R .note -R .comment -R .eh_frame

# ── Layout constants ───────────────────────────────────────────────────────────
MBR_SIZE    = 512
STAGE2_SIZE = 8192              # 8 KB — padded to this exact size
DISK_SIZE   = 2                 # 2 MB disk image

# ── Source files ───────────────────────────────────────────────────────────────
KERNEL_SRCS = kernel/main.c \
              kernel/vga.c \
			  kernel/serial.c \
              kernel/lib/string.c \
              kernel/arch/gdt.c \
              kernel/arch/idt.c \
              kernel/arch/pic.c \
              kernel/arch/interrupt.c

KERNEL_ASM = kernel/arch/interrupts.S

# ── Output files ───────────────────────────────────────────────────────────────
OBJ_DIR    = build
MBR_BIN    = $(OBJ_DIR)/mbr.bin
STAGE2_BIN = $(OBJ_DIR)/stage2.bin
KERNEL_OBJS = $(patsubst %.c,$(OBJ_DIR)/%.o,$(KERNEL_SRCS)) \
              $(patsubst %.S,$(OBJ_DIR)/%.o,$(KERNEL_ASM))
KERNEL_ELF = $(OBJ_DIR)/kernel.elf
KERNEL_BIN = $(OBJ_DIR)/kernel.bin
IMAGE      = aeon.img
RAW_BIN    = aeon.bin

# ── Default target ─────────────────────────────────────────────────────────────
all: $(RAW_BIN)

# ── Assemble MBR bootloader ────────────────────────────────────────────────────
$(MBR_BIN): boot/mbr.asm | $(OBJ_DIR)
	$(NASM) $(NASMFLAGS) boot/mbr.asm -o $(MBR_BIN)

# ── Assemble Stage 2 loader ────────────────────────────────────────────────────
$(STAGE2_BIN): boot/stage2.asm | $(OBJ_DIR)
	$(NASM) $(NASMFLAGS) boot/stage2.asm -o $(STAGE2_BIN)

# ── Compile kernel C sources ───────────────────────────────────────────────────
$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# ── Assemble kernel assembly sources ───────────────────────────────────────────────
$(OBJ_DIR)/%.o: %.S | $(OBJ_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# ── Link kernel ELF ────────────────────────────────────────────────────────────
$(KERNEL_ELF): $(KERNEL_OBJS) linker.ld
	$(LD) $(LDFLAGS) $(KERNEL_OBJS) -o $(KERNEL_ELF) 2>&1

# ── Convert kernel ELF to raw binary ──────────────────────────────────────────
$(KERNEL_BIN): $(KERNEL_ELF)
	$(OBJCOPY) $(OBJCOPYFLAGS) $(KERNEL_ELF) $(KERNEL_BIN)

# ── Combine into raw binary ────────────────────────────────────────────────────
$(RAW_BIN): $(MBR_BIN) $(STAGE2_BIN) $(KERNEL_BIN)
	@echo "Building raw image..."
	@cp $(STAGE2_BIN) $(OBJ_DIR)/stage2_padded.bin
	@truncate -s $(STAGE2_SIZE) $(OBJ_DIR)/stage2_padded.bin
	@cat $(MBR_BIN) $(OBJ_DIR)/stage2_padded.bin $(KERNEL_BIN) > $(RAW_BIN)
	@SIZE=$$(stat -c%s $(RAW_BIN) 2>/dev/null || echo "???") ; echo "Raw binary: $(RAW_BIN) ($$SIZE bytes)"

# ── Build disk image ────────────────────────────────────────────────────────────
image: $(RAW_BIN)
	$(DD) if=/dev/zero of=$(IMAGE) bs=1M count=$(DISK_SIZE) status=none
	$(DD) if=$(RAW_BIN) of=$(IMAGE) bs=512 conv=notrunc status=none
	@echo "Disk image: $(IMAGE)"

# ── Run in QEMU ────────────────────────────────────────────────────────────────
run: image
	$(QEMU) -drive format=raw,file=$(IMAGE) -m 128M -nographic

# ── Debug in QEMU with GDB stub ────────────────────────────────────────────────
debug: image
	$(QEMU) -drive format=raw,file=$(IMAGE) -m 128M -nographic \
                 -S -gdb tcp::1234

# ── Smoke test ──────────────────────────────────────────────────────────────────
test: image
	@timeout 5 $(QEMU) -drive format=raw,file=$(IMAGE) -m 128M -nographic \
                 -serial mon:stdio 2>/dev/null | head -50 | \
                 grep -q "AeonKernel boot OK" && \
                 echo "TEST PASS: AeonKernel boot OK detected" || \
                 echo "TEST FAIL: AeonKernel boot OK not detected"

# ── Clean ───────────────────────────────────────────────────────────────────────
clean:
	rm -rf $(OBJ_DIR) $(RAW_BIN) $(IMAGE)
	find kernel -name '*.o' -delete

# ── Create build directory ──────────────────────────────────────────────────────
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

.PHONY: all image run debug test clean
