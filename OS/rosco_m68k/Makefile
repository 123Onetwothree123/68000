# rosco_m68k 软件 —— 68000 模拟器移植构建
#
# 依赖：m68k-elf-gcc（AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）
# 产出：HELLO_EMU.bin / LIFE_EMU.bin（直接喂给模拟器）
# 运行：printf 'c\n' | build/68000 HELLO_EMU.bin   # SDB 提示符下输入 c 继续
#
# 说明：
# - rosco 程序的入口约定是 kmain()（glue/crt0.S 跳 kmain 而不是 main）。
# - 程序的字符 I/O 原本走 ROM 固件（MC68681 DUART），这里由 glue/rosco_glue.c
#   替换为模拟器内存映射 UART（$F10000/$F10001）；printf 走 newlib，
#   由 glue/uart.c 的 syscall stub 落到同一个 UART。

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy

ROSCO_INC = code/software/libs/src/machine/include

CFLAGS  = -m68000 -Os -ffreestanding -fno-builtin -Wall -Wextra -I$(ROSCO_INC)
ASFLAGS = -m68000
LDFLAGS = -m68000 -nostartfiles -T glue/linker.ld

# 适配层（每个镜像都要链接）
GLUE_OBJS = glue/crt0.o glue/uart.o glue/rosco_glue.o

all: HELLO_EMU.bin LIFE_EMU.bin

HELLO_EMU.elf: $(GLUE_OBJS) hello-world/kmain.o
	$(CC) $(LDFLAGS) $^ -lc -o $@

LIFE_EMU.elf: $(GLUE_OBJS) code/software/life/kmain.o code/software/life/life.o
	$(CC) $(LDFLAGS) $^ -lc -o $@

%_EMU.bin: %_EMU.elf
	$(OBJCOPY) -O binary $< $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@

clean:
	rm -f glue/*.o hello-world/*.o code/software/life/*.o *_EMU.elf *_EMU.bin

.PHONY: all clean
