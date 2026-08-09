# uC/OS-III —— 68000 模拟器移植构建
#
# 依赖：m68k-elf-gcc（AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）
# 产出：UCOS3_EMU.bin（直接喂给模拟器）
# 运行：IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 UCOS3_EMU.bin
#
# 说明：uC/OS-III 依赖 uC-CPU（cpu_core）与 uC-LIB（lib_def.h），均已入库：
#   Source/  uC/OS-III V3.08.02 内核（上游原样）
#   uC-CPU/  uC-CPU（上游原样，只用 cpu_core.c/cpu_core.h/cpu_def.h）
#   uC-LIB/  uC-LIB（上游原样，只用 lib_def.h）

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
AS      = $(CC)
OBJCOPY = $(CROSS)objcopy

CFLAGS  = -m68000 -Os -ffreestanding -fno-builtin -Wall -Wextra -I. -ISource -IuC-CPU -IuC-LIB
ASFLAGS = -m68000
LDFLAGS = -m68000 -nostartfiles -T linker.ld

# uC/OS-III 内核（os_cfg.h 关闭的模块会编成空目标文件，一并编译无害）
KERNEL_SRCS = Source/os_core.c \
              Source/os_cfg_app.c \
              Source/os_dbg.c \
              Source/os_flag.c \
              Source/os_mem.c \
              Source/os_msg.c \
              Source/os_mutex.c \
              Source/os_prio.c \
              Source/os_q.c \
              Source/os_sem.c \
              Source/os_stat.c \
              Source/os_task.c \
              Source/os_tick.c \
              Source/os_time.c \
              Source/os_tmr.c \
              Source/os_var.c

OBJS = crt0.o \
       uart.o \
       os_cpu_a.o \
       os_cpu_c.o \
       uC-CPU/cpu_core.o \
       $(KERNEL_SRCS:.c=.o) \
       app.o

HDRS = os_cfg.h os_cfg_app.h cpu_cfg.h cpu.h os_cpu.h app_cfg.h Source/os.h

all: UCOS3_EMU.bin

UCOS3_EMU.bin: UCOS3_EMU.elf
	$(OBJCOPY) -O binary $< $@

UCOS3_EMU.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -lc -o $@

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

os_cpu_a.o: os_cpu_a.s
	$(AS) $(ASFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) UCOS3_EMU.elf UCOS3_EMU.bin

.PHONY: all clean
