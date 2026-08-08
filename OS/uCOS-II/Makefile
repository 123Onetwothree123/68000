# uC/OS-II —— 68000 模拟器移植构建
#
# 依赖：m68k-elf-gcc（AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）
# 产出：UCOS_EMU.bin（直接喂给模拟器）
# 运行：IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 UCOS_EMU.bin
#
# 说明：newlib 的 printf 需要 libc（含 __divsi3 等），链接用 gcc 驱动自动带 libgcc。

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
AS      = $(CC)
OBJCOPY = $(CROSS)objcopy

CFLAGS  = -m68000 -Os -ffreestanding -fno-builtin -Wall -Wextra -I. -ISource
ASFLAGS = -m68000
LDFLAGS = -m68000 -nostartfiles -T linker.ld

OBJS = crt0.o \
       uart.o \
       os_cpu_a.o \
       os_cpu_c.o \
       ucos_ii.o \
       app.o

all: UCOS_EMU.bin

UCOS_EMU.bin: UCOS_EMU.elf
	$(OBJCOPY) -O binary $< $@

UCOS_EMU.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -lc -o $@

# uC/OS-II 核心：ucos_ii.c 以 OS_MASTER_FILE 方式包含全部 os_*.c
ucos_ii.o: Source/ucos_ii.c Source/ucos_ii.h Source/os_cfg.h os_cpu.h
	$(CC) $(CFLAGS) -c $< -o $@

os_cpu_c.o: os_cpu_c.c Source/ucos_ii.h Source/os_cfg.h os_cpu.h
	$(CC) $(CFLAGS) -c $< -o $@

os_cpu_a.o: os_cpu_a.s
	$(AS) $(ASFLAGS) -c $< -o $@

%.o: %.c Source/ucos_ii.h Source/os_cfg.h os_cpu.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@

clean:
	rm -f *.o UCOS_EMU.elf UCOS_EMU.bin

.PHONY: all clean
