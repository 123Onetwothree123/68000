# CoreMark（68000 模拟器移植）

EEMBC CoreMark 1.0 上游源码直接入库，配裸机移植层后跑在 68000 模拟器上，用于验证模拟器 CPU 指令语义的正确性（CRC 比对）。

## 内容

```
core_main.c / core_list_join.c / core_matrix.c / core_state.c / core_util.c / coremark.h
            CoreMark 上游源码（未改动）
core_portme.h / core_portme.c
            移植层：类型定义、种子、计时（指令计数器）、ee_printf、portable_malloc
crt0.S      启动代码（放开 IPL -> 清 BSS -> newlib 初始化 -> main）+ 节拍 ISR
uart.c      UART 驱动 + newlib syscall stub（与 uCOS-II 移植相同）
linker.ld   链接脚本：向量表
Makefile    构建（m68k-elf-gcc）
Makefile.eembc / README.eembc.md
            上游自带的构建系统与说明（未使用，改名保留）
barebones/ linux/ ... 上游各平台参考移植（未使用）
```

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
make                    # 产出 COREMARK_EMU.bin（默认 ITERATIONS=30）
make ITERATIONS=10      # 可改迭代数
```

## 运行

```sh
printf 'c\n' | timeout 120 ./build/68000 OS/coremark/COREMARK_EMU.bin
# SDB（默认启用）提示符靠 stdin 的 'c' 跳过；跑完后 main 死循环，由 timeout 收尾
```

- 不再需要 IRQ 环境变量：计时直接读模拟器的指令计数器
- 正常输出末尾为 `Correct operation validated. ...`，无 `Errors detected`；
  list/matrix/state 三项 CRC 与上游 `core_main.c` 内置期望值一致即证明指令语义正确
- 成绩读法：`Iterations/Sec` = 每百万条指令的迭代数（与宿主速度无关的 CPU 效率指标）
- 退出：`Ctrl-C` 或靠 `timeout`

## 移植要点

- **校验配置**：默认 `TOTAL_DATA_SIZE=2000`（`PERFORMANCE_RUN`，种子 0/0/0x66），
  对应 `core_main.c` 里 known_id=3（2K performance，seedcrc `0xe9f5`）的内置 CRC 表；
  迭代数不影响 crclist/crcmatrix/crcstate（首迭代即定型），smoke test 用少量迭代即可完整校验。
- **计时**：模拟器的指令计数器总线设备（`0xF20000`，8 字节大端，值为 CPU 已执行指令数，
  实现见 `src/peripheral/insn_counter.*`）。`barebones_clock()` 读低 32 位；
  约定 1 "秒" = 100 万条指令（`EE_TICKS_PER_SEC=1000000`），
  于是 `Iterations/Sec` = 每百万指令迭代数，是与宿主速度无关的 CPU 效率指标。
- **ITERATIONS=30 的由来**：单次迭代约 40 万条指令；CoreMark 要求报告时长 ≥ 10 "秒"
  （否则打印 `Errors detected`），30 次迭代 ≈ 1200 万条指令 ≈ 12 "秒"，达标。
- **内存/输出**：`MEM_METHOD=MEM_MALLOC`（newlib malloc，堆从链接脚本 `_end` 起，见 uart.c 的 sbrk）；
  `ee_printf` = newlib `vprintf` -> `write` -> UART（$F10001）。栈顶 $100000（linker.ld `STACK_TOP`）。
- **HAS_FLOAT=0**：68000 无 FPU，成绩报告用整数（只影响 `Total time (secs)` 等的打印类型，
  不影响 CRC 校验）。
