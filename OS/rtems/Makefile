# RTEMS —— 68000 模拟器移植构建（无 RTEMS 专用工具链，m68k-elf-gcc 直编 cpukit）
#
# 依赖：m68k-elf-gcc（同 uCOS-II 移植）
# 产出：RTEMS_EMU.bin（直接喂给模拟器）
# 运行：printf 'c\n' | IRQ_LEVEL=7 IRQ_INTERVAL=500000 timeout 60 ./build/68000 OS/rtems/RTEMS_EMU.bin
#
# 说明：
# - 编译范围：cpukit 的 score(+m68k cpu 口) / sapi / rtems 三个子集，
#   绕过 waf，用 --whole-archive 保证 linker set（sysinit 项）完整链接。
# - cpuopts.h 为手工空配置（见 include/），等价于 waf 最小配置。
# - -D_VBR=0xFFFFFFFF：m68000 无 VBR，令 cpu.c 的 m68k_get_vbr() 返回
#   "向量表在 ROM" 哨兵值，实际向量表由 linker.ld 预置（见 README）。

CROSS   = m68k-elf-
CC      = $(CROSS)gcc
AR      = $(CROSS)ar
OBJCOPY = $(CROSS)objcopy

RTEMS_SRC = rtems-src/cpukit

# __RTEMS_SIZEOF_*__：上游由 RTEMS 补丁版 GCC 预定义，此处按本移植
# 头文件组合（RTEMS machine/_types.h + 原版 time_t=__int_least64_t）给出。
CPUFLAGS = -m68000 -D__rtems__ -D_VBR=0xFFFFFFFF \
           -D__RTEMS_SIZEOF_BLKCNT_T__=4 -D__RTEMS_SIZEOF_BLKSIZE_T__=4 \
           -D__RTEMS_SIZEOF_INO_T__=8 -D__RTEMS_SIZEOF_MODE_T__=4 \
           -D__RTEMS_SIZEOF_OFF_T__=8 -D__RTEMS_SIZEOF_TIME_T__=8
INCLUDES = -Iinclude \
           -I$(RTEMS_SRC)/include \
           -I$(RTEMS_SRC)/contrib/include \
           -I$(RTEMS_SRC)/score/cpu/m68k/include \
           -Ibsp
# -std=gnu17：GCC16 默认 gnu23 会把隐式声明/指针类型不匹配升级为 error，
#             RTEMS 6 代码按 C11 语义编写。
# -Wno-error=incompatible-pointer-types：kern_tc.c 的 PPS 代码存在
#             u_int*/uint32_t* 双关（m68k newlib 下 uint32_t=unsigned long，
#             两者同宽，上游用旧 GCC 只报警告），降级为警告。
CFLAGS   = $(CPUFLAGS) -std=gnu17 -Os -g -Wall \
           -Wno-error=incompatible-pointer-types -MMD -MP $(INCLUDES)
ASFLAGS  = $(CPUFLAGS) $(INCLUDES)
LDFLAGS  = -m68000 -nostartfiles -T linker.ld

BUILD = build

# --- RTEMS cpukit 核心子集 ---
# 上游按配置条件编译、本移植（UP/无MP/无SMP）排除的文件：
#   exceptionmapping.c      仅 SPARC（依赖 _CPU_Exception_*）
#   mpci/objectmp/threadmp  仅多处理（RTEMS_MULTIPROCESSING）
#   *smp*.c / percpujobs    仅 SMP（"simple" 不含子串 "smp"，模式安全）
#   *cbs*.c                 CBS 调度器（依赖 confdefs 的 CBS 配置常量）
SCORE_C = $(filter-out $(wildcard $(RTEMS_SRC)/score/src/*smp*.c) \
          $(wildcard $(RTEMS_SRC)/score/src/*cbs*.c) \
          $(RTEMS_SRC)/score/src/exceptionmapping.c \
          $(RTEMS_SRC)/score/src/wkspacemallocinitdefault.c \
          $(RTEMS_SRC)/score/src/stackallocatorforidle.c \
          $(RTEMS_SRC)/score/src/stackallocatorinit.c \
          $(RTEMS_SRC)/score/src/mpci.c \
          $(RTEMS_SRC)/score/src/mpcidefault.c \
          $(RTEMS_SRC)/score/src/objectmp.c \
          $(RTEMS_SRC)/score/src/threadmp.c \
          $(RTEMS_SRC)/score/src/percpujobs.c \
          $(RTEMS_SRC)/score/src/schedulerstrongapa.c \
          $(RTEMS_SRC)/score/src/threadqextractwithproxy.c \
          $(RTEMS_SRC)/score/src/threadunpin.c,\
          $(wildcard $(RTEMS_SRC)/score/src/*.c)) \
          $(RTEMS_SRC)/score/src/contrib/kern_tc.c \
          $(RTEMS_SRC)/score/cpu/m68k/cpu.c \
          $(RTEMS_SRC)/score/cpu/m68k/__m68k_read_tp.c
SAPI_C  = $(filter-out $(RTEMS_SRC)/sapi/src/sysinitverbose.c,\
          $(wildcard $(RTEMS_SRC)/sapi/src/*.c))
# 排除多处理（*mp.c / mp.c）与 _TOD_mktime（由 RTEMS 补丁版 newlib 提供）的文件
RTEMS_C = $(filter-out %mp.c \
          $(RTEMS_SRC)/rtems/src/taskconstructuser.c \
          $(RTEMS_SRC)/rtems/src/workspacegreedy.c,\
          $(wildcard $(RTEMS_SRC)/rtems/src/*.c))
# libcsupport / dev / libmd 最小子集：printk 族、assoc、堆扩展、_IO_Vprintf、SHA256
EXTRA_C = $(RTEMS_SRC)/libcsupport/src/printk.c \
          $(RTEMS_SRC)/libcsupport/src/vprintk.c \
          $(RTEMS_SRC)/libcsupport/src/print_printf.c \
          $(RTEMS_SRC)/libcsupport/src/printk_plugin.c \
          $(RTEMS_SRC)/libcsupport/src/rtems_putc.c \
          $(RTEMS_SRC)/libcsupport/src/rtems_put_char.c \
          $(RTEMS_SRC)/libcsupport/src/getchark.c \
          $(RTEMS_SRC)/libcsupport/src/assocptrbylocal.c \
          $(RTEMS_SRC)/dev/ioprintf.c \
          $(RTEMS_SRC)/dev/contrib/iovprintf.c \
          $(RTEMS_SRC)/libmd/sha256c.c \
          $(RTEMS_SRC)/base64/base64-encode.c

SCORE_O = $(patsubst %.c,$(BUILD)/%.o,$(notdir $(SCORE_C)))
EXTRA_O = $(patsubst %.c,$(BUILD)/%.o,$(notdir $(EXTRA_C)))
SAPI_O  = $(patsubst %.c,$(BUILD)/%.o,$(notdir $(SAPI_C)))
RTEMS_O = $(patsubst %.c,$(BUILD)/%.o,$(notdir $(RTEMS_C)))
CPUASM_O = $(BUILD)/cpu_asm.o

BSP_O = $(BUILD)/crt0.o $(BUILD)/start.o $(BUILD)/uart.o
APP_O = $(BUILD)/init.o

all: RTEMS_EMU.bin

RTEMS_EMU.bin: RTEMS_EMU.elf
	$(OBJCOPY) -O binary $< $@

# 说明：与上游一致使用普通归档语义（rtems/src/tasks.c 等默认信息与
# confdefs 生成的定义冲突，不能 --whole-archive）；sysinit linker-set 项
# 所在且无符号引用的对象用 -u 强制拉入（_Thread_Create_idle 创建 idle 任务）。
RTEMS_EMU.elf: $(BSP_O) $(APP_O) $(BUILD)/librtemscpu.a linker.ld
	$(CC) $(LDFLAGS) $(BSP_O) $(APP_O) \
	    -Wl,-u,_Thread_Create_idle \
	    $(BUILD)/librtemscpu.a -lc -o $@

$(BUILD)/librtemscpu.a: $(SCORE_O) $(SAPI_O) $(RTEMS_O) $(EXTRA_O) $(CPUASM_O)
	rm -f $@
	$(AR) rcs $@ $^

# cpukit 各目录的编译规则
$(BUILD)/%.o: $(RTEMS_SRC)/score/src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/score/src/contrib/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/score/cpu/m68k/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/libcsupport/src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/dev/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/dev/contrib/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/libmd/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/base64/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/cpu_asm.o: $(RTEMS_SRC)/score/cpu/m68k/cpu_asm.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/sapi/src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: $(RTEMS_SRC)/rtems/src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# BSP 与应用
$(BUILD)/crt0.o: bsp/crt0.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@
$(BUILD)/%.o: bsp/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: app/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD) RTEMS_EMU.elf RTEMS_EMU.bin

-include $(wildcard $(BUILD)/*.d)

.PHONY: all clean
