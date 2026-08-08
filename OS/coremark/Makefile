# CoreMark —— 68000 模拟器移植构建
#
# 依赖：m68k-elf-gcc（AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）
# 产出：COREMARK_EMU.bin（直接喂给模拟器）
# 运行：printf 'c\n' | IRQ_LEVEL=7 IRQ_INTERVAL=100000 build/68000 COREMARK_EMU.bin
#
# ITERATIONS 为 smoke test 迭代数（模拟器指令速度有限，先用小值验证正确性）。

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
AS      = $(CC)
OBJCOPY = $(CROSS)objcopy

ITERATIONS ?= 3

CFLAGS  = -m68000 -Os -ffreestanding -fno-builtin -Wall -Wextra -I. \
          -DITERATIONS=$(ITERATIONS) \
          -DFLAGS_STR="\"-m68000 -Os (m68k-elf-gcc)\""
ASFLAGS = -m68000
LDFLAGS = -m68000 -nostartfiles -T linker.ld

OBJS = crt0.o \
       uart.o \
       core_portme.o \
       core_main.o \
       core_list_join.o \
       core_matrix.o \
       core_state.o \
       core_util.o

all: COREMARK_EMU.bin

COREMARK_EMU.bin: COREMARK_EMU.elf
	$(OBJCOPY) -O binary $< $@

COREMARK_EMU.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -lc -o $@

%.o: %.c coremark.h core_portme.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) -c $< -o $@

clean:
	rm -f *.o COREMARK_EMU.elf COREMARK_EMU.bin

.PHONY: all clean
