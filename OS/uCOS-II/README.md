# uC/OS-II（68000 模拟器移植）

抢占式实时内核 uC/OS-II V2.91（Jean J. Labrosse），官方 68000 移植适配 GNU 工具链后跑在模拟器裸机上。

## 内容

```
Source/     内核核心源码（V2.91 官方：ucos_ii.c 以 OS_MASTER_FILE 方式包含全部 os_*.c）
            app_cfg.h / os_cfg.h  本移植配置（os_cfg.h 顶部注释里有说明）
os_cpu.h    68000 移植头：类型、临界区（方法 1：ORI/ANDI 到 SR，GCC 安全）、OS_TASK_SW=TRAP #0
os_cpu_c.c  68000 移植 C 代码：OSTaskStkInit（15 寄存器帧 + SR + PC + 伪返回地址 + pdata）、hooks
os_cpu_a.s  68000 移植汇编（GNU as）：OSStartHighRdy / OSCtxSw / OSIntCtxSw / OSTickISR / OSIntExit68K
app.c       演示应用：Task1(prio1)/Task2(prio2) 周期打印 + Task3(prio3) UART 回显，互斥锁串行化 printf
crt0.S      启动代码（清 BSS → newlib 初始化 → main）
uart.c      UART 驱动 + newlib syscall stub
linker.ld   链接脚本：向量表（$7C=节拍 ISR、$80=TRAP #0 切换）
Makefile    构建（m68k-elf-gcc）
```

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
make            # 产出 UCOS_EMU.bin
```

## 运行

```sh
IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 OS/uCOS-II/UCOS_EMU.bin
# 若编译时启用了 SDB（默认启用）：进入 SDB 提示符后输入 c 回车，即继续运行
```

- `IRQ_INTERVAL=<指令数>`：每执行这么多条指令触发一次系统节拍 IRQ（越小 tick 越快）
- `IRQ_LEVEL=7`：节拍中断优先级必须为 7 —— 向量固定在链接脚本的 `$7C`（(24+7)*4）；若改用其他级别需同步改 `linker.ld`
- 运行后任务在终端滚动打印；键盘输入会被 Task3 逐行回显（`Task3 (prio 3) echo: "..."`）
- 退出：`Ctrl-C`（模拟器恢复终端后退出）

## 移植要点

- **系统节拍**：模拟器的通用周期 IRQ（`atari_st.cpp`）驱动。硬件定时器中断会自动撤除，`OSTickISR` 无需清定时器。
- **上下文切换**：`OS_TASK_SW()` = `TRAP #0`（向量 32 → `$80`），与官方 68000 移植一致；
  任务栈帧 = D0-D7/A0-A6（15 寄存器，movem 按寄存器号升序取数）+ SR + PC + 伪返回地址 + pdata，
  RTE 后 SP 与 GCC 的 `jsr` 调用帧完全吻合，任务参数从 `4(SP)` 读到。
- **临界区**：`OS_CRITICAL_METHOD 1`（`ORI #$0700,SR` / `ANDI #$F8FF,SR`），不改栈指针，
  避免与 GCC 的 SP 相对寻址冲突；`ANDI #$F8FF` 只清 IPL，保留 S 位（任务全程监督模式）。
- **OS_Sched 临界区保护**：`OS_TASK_SW()` 在临界区内执行，TRAP 处理全程 IPL=7，节拍不可能打断切换过程。
- **atari_st.cpp**：通用定时器向量检查从"等于 EmuTOS `_int_vbl` 地址"放宽为"非 0 即已安装"，
  EmuTOS 行为不变（其向量恒为 0xE00772），裸机 RTOS 得以使用该定时器。
