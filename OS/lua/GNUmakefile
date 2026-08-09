# Lua —— 68000 模拟器移植构建
#
# 依赖：m68k-elf-gcc（AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）
# 产出：LUA_EMU.bin（直接喂给模拟器）
# 运行：build/68000 LUA_EMU.bin（SDB 提示符下输入 c 回车继续）
#
# 说明：68000 无 FPU，-m68000 默认软浮点（libgcc）。
# 该模拟器 ADD/SUB 系指令不更新 X 标志（实测确认），libgcc 的 __muldf3/
# __divdf3/__mulsf3 进位链因此算错；fixfp.c 提供不依赖 X 标志的替换实现。
# -DLUA_32BITS：整数 int32 + 浮点 float32，规避 64 位整数的 addx/subx 路径
#（newlib printf %lld 等 64 位除法同样受 X 标志 bug 影响）。
# 上游源码不做任何修改，移植胶层全部在 crt0.S / uart.c / fixfp.c / linker.ld。

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
AS      = $(CC)
OBJCOPY = $(CROSS)objcopy

CFLAGS  = -m68000 -O2 -ffreestanding -DLUA_32BITS -Wall -Wextra -I.
ASFLAGS = -m68000
LDFLAGS = -m68000 -nostartfiles -T linker.ld

# Lua 内核（l*.c 去掉库与前端）
CORE_O = lapi.o lcode.o lctype.o ldebug.o ldo.o ldump.o lfunc.o lgc.o \
         llex.o lmem.o lobject.o lopcodes.o lparser.o lstate.o lstring.o \
         ltable.o ltm.o lundump.o lvm.o lzio.o
# 标准库（ltests.c 是内部测试用，不编）
LIB_O  = lauxlib.o lbaselib.o lcorolib.o ldblib.o liolib.o lmathlib.o \
         loadlib.o loslib.o lstrlib.o ltablib.o lutf8lib.o linit.o

OBJS = crt0.o uart.o fixfp.o $(CORE_O) $(LIB_O) lua.o

all: LUA_EMU.bin

LUA_EMU.bin: LUA_EMU.elf
	$(OBJCOPY) -O binary $< $@

LUA_EMU.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -lm -lc -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) -c $< -o $@

clean:
	rm -f *.o LUA_EMU.elf LUA_EMU.bin

.PHONY: all clean
