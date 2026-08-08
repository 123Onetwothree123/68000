# CoreMark（68000 模拟器移植）

EEMBC CoreMark 1.0 上游源码直接入库，配裸机移植层后跑在 68000 模拟器上，用于验证模拟器 CPU 指令语义的正确性（CRC 比对）。

## 内容

```
core_main.c / core_list_join.c / core_matrix.c / core_state.c / core_util.c / coremark.h
            CoreMark 上游源码（未改动）
core_portme.h / core_portme.c
            移植层：类型定义、种子、计时（tick）、ee_printf、portable_malloc
crt0.S      启动代码（放开 IPL -> 清 BSS -> newlib 初始化 -> main）+ 节拍 ISR（tick_isr）
uart.c      UART 驱动 + newlib syscall stub（与 uCOS-II 移植相同）
linker.ld   链接脚本：向量表（$7C = 周期 IRQ 节拍 tick_isr）
Makefile    构建（m68k-elf-gcc）
Makefile.eembc / README.eembc.md
            上游自带的构建系统与说明（未使用，改名保留）
barebones/ linux/ ... 上游各平台参考移植（未使用）
```

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
make                    # 产出 COREMARK_EMU.bin（默认 ITERATIONS=3）
make ITERATIONS=10      # 可改迭代数
```

## 运行

```sh
printf 'c\n' | IRQ_LEVEL=7 IRQ_INTERVAL=100000 timeout 300 ./build/68000 OS/coremark/COREMARK_EMU.bin
# SDB（默认启用）提示符靠 stdin 的 'c' 跳过；跑完后 main 死循环，由 timeout 收尾
```

- `IRQ_LEVEL=7`：周期 IRQ 级别，向量固定在链接脚本 `$7C`（(24+7)*4）；改级别需同步改 `linker.ld`
- `IRQ_INTERVAL=<指令数>`：每执行这么多条指令触发一次节拍 IRQ
- 正常输出末尾为 `Correct operation validated. ...`，无 `Errors detected`；
  list/matrix/state 三项 CRC 与上游 `core_main.c` 内置期望值一致即证明指令语义正确
- 退出：`Ctrl-C` 或靠 `timeout`

## 移植要点

- **校验配置**：默认 `TOTAL_DATA_SIZE=2000`（`PERFORMANCE_RUN`，种子 0/0/0x66），
  对应 `core_main.c` 里 known_id=3（2K performance，seedcrc `0xe9f5`）的内置 CRC 表；
  迭代数不影响 crclist/crcmatrix/crcstate（首迭代即定型），smoke test 用少量迭代即可完整校验。
- **计时**：模拟器周期 IRQ 驱动。`crt0.S` 里 `tick_isr` 只做 `tick_count++` + `RTE`
  （硬件定时器中断自动撤除，无需清中断）；`barebones_clock()` 直接返回 tick 数。
  tick 速率取决于模拟器指令速度与 `IRQ_INTERVAL`，并非真实时间，约定 1 tick = 1 "秒"
  （`EE_TICKS_PER_SEC=1`），只为满足 CoreMark 的报告/校验流程。
- **IPL 必须放开**：CPU 复位后 SR=0x2700（IPL=7），level 7 IRQ 要求当前 IPL < 7，
  所以 `_start` 第一条指令就是 `andi #$F8FF,%sr`，否则节拍永远不触发（uC/OS-II 靠任务栈帧
  SR=0 隐式放开，裸机程序要自己放开）。
- **ITERATIONS=3 的由来**：单次迭代约 40 万条指令，`IRQ_INTERVAL=100000` 下约 4 tick/次；
  CoreMark 要求报告时长 ≥ 10 "秒"（否则打印 `Errors detected`），3 次迭代 ≈ 12 tick，刚好达标。
- **内存/输出**：`MEM_METHOD=MEM_MALLOC`（newlib malloc，堆从链接脚本 `_end` 起，见 uart.c 的 sbrk）；
  `ee_printf` = newlib `vprintf` -> `write` -> UART（$F10001）。栈顶 $100000（linker.ld `STACK_TOP`）。
- **HAS_FLOAT=0**：68000 无 FPU，成绩报告用整数（只影响 `Total time (secs)` 等的打印类型，
  不影响 CRC 校验）。
