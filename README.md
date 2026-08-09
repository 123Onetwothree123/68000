# 68000 模拟器

一个用 C++23 编写的 Motorola 68000 模拟器，CPU 核心与整机解耦（总线 + Machine 接口），带串口终端、SDB 调试器和终端图形前端，目前已移植运行 EmuTOS（Atari ST 开源操作系统）。

## 特性

- MC68000 指令集（数据传送/算术/逻辑/移位/分支/BCD/位操作等整数指令族）
- CPU 核心与整机解耦：
  - `memory` 是总线 + RAM/ROM，外设通过 `MapIo` 挂接 `BusDevice`
  - 整机实现 `Machine` 接口（`Tick` / `PollInterrupt`），不挂即为纯 CPU + 内存裸机
- 16MB 内存（Kconfig 可配），镜像加载（`.bin`/`.img` 二进制 / `.hex` Intel HEX）
  - `.img` 按 Atari ST ROM 处理：加载到 `0xE00000`，复位向量复制到低端
- 串口终端（内存映射 UART）：状态 `$F10000`，数据 `$F10001`（写 = 输出字符）
- Atari ST 硬件：MFP 68901（Timer C）、IKBD/ACIA 键盘、Shifter 视频、Blitter（完整位块传输）
- 终端图形前端（`INTERACTIVE=1`）：实时渲染 640x400 单色屏（`█▓▒░` 灰度，自适应终端行高），键盘模拟鼠标
- 周期 IRQ 定时器：环境变量 `IRQ_INTERVAL=<指令数>`、`IRQ_LEVEL=<1-7>`
- SDB 内置调试器（表达式求值、内存查看、监视点，linenoise 交互）
- Kconfig 构建配置（`make menuconfig`）：CPU 型号、内存大小、编译器、优化级别、LTO/PGO 等

## 构建

```sh
cmake -B build
make -C build            # 产出 build/68000
make -C build menuconfig # 可选：调整构建配置
```

## 运行

```sh
build/68000 <程序.bin|.hex>                # 裸机 68k 程序（输出走 UART）
build/68000                               # 无参数：内置冒烟镜像

# EmuTOS（Atari ST），终端图形模式：
INTERACTIVE=1 IRQ_LEVEL=4 IRQ_INTERVAL=20000 build/68000 OS/EmuTOS/etos256us.img

# 同上但进入 SDB 调试器（去掉 INTERACTIVE 即可）
IRQ_LEVEL=4 IRQ_INTERVAL=20000 build/68000 OS/EmuTOS/etos256us.img
```

交互模式按键（EmuTOS 自带键盘鼠标模拟）：

| 按键 | 作用 |
|---|---|
| `Alt + 方向键` | 移动鼠标指针 |
| `Alt + Insert` / `Alt + Home` | 鼠标左键 / 右键 |
| 字母数字回车等 | Atari ST 键盘 |
| `q` / `Ctrl-C` | 退出模拟器 |

## 已移植的操作系统/软件

| 移植日期 | 系统 | 上游 | 说明 | 运行 |
|---|---|---|---|---|
| 2026-08-08 | EmuTOS | [emutos/emutos](https://github.com/emutos/emutos) | Atari ST 开源 TOS，AES 桌面可操作（键盘模拟鼠标）；软驱/硬盘未模拟 | `INTERACTIVE=1 IRQ_LEVEL=4 IRQ_INTERVAL=20000 build/68000 OS/EmuTOS/etos256us.img` |
| 2026-08-08 | uC/OS-II | [ggangliu/uC-OS-II](https://github.com/ggangliu/uC-OS-II) | 抢占式实时内核 V2.91，68000 官方移植（Labrosse）适配 GNU 工具链；三任务演示（优先级抢占 + 互斥锁 + UART 回显） | 见 `OS/uCOS-II/README.md` |
| 2026-08-08 | CoreMark | [eembc/coremark](https://github.com/eembc/coremark) | EEMBC 基准测试，三项 CRC 全部验证通过；按指令计数器计分（每百万指令迭代数） | `build/68000 OS/coremark/COREMARK_EMU.bin`（SDB 里输 `c` 继续） |
| 2026-08-08 | rosco_m68k | [rosco-m68k/rosco_m68k](https://github.com/rosco-m68k/rosco_m68k) | 68000 自制板生态示例软件：hello-world + Conway 生命游戏（DUART 已由 glue 层替换为模拟器 UART） | `build/68000 OS/rosco_m68k/HELLO_EMU.bin` / `LIFE_EMU.bin` |
| 2026-08-08 | uC/OS-III | [weston-embedded/uC-OS3](https://github.com/weston-embedded/uC-OS3) | 抢占式实时内核 V3.08.02，port 层由 uC/OS-II 移植改造；三任务演示 | `IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 OS/uCOS-III/UCOS3_EMU.bin`（SDB 里输 `c` 继续） |
| 2026-08-08 | RTEMS | [RTEMS/rtems](https://github.com/RTEMS/rtems) | 工业级 RTOS 6.1，m68k-elf-gcc 直编 cpukit 最小子集 + 手写 BSP；Init + 双任务 | `build/68000 OS/rtems/RTEMS_EMU.bin` |
| 2026-08-08 | Lua | [lua/lua](https://github.com/lua/lua) | Lua 5.5 解释器裸机移植，REPL 可交互（软浮点为自研定点/浮点实现，见 OS/lua/README.md） | `build/68000 OS/lua/LUA_EMU.bin` |

## 目录结构

```
src/            CPU 核心（译码/执行）、总线 memory、SDB 调试器、交互前端
src/machine/    整机接口（Machine）与 Atari ST 整机（MFP/IKBD/Shifter/Blitter）
src/peripheral/ 内存映射 UART
OS/             操作系统移植（EmuTOS 上游源码 + 预构建 ROM img、uC/OS-II 内核 + 68000 移植）
link/           m68k-elf-gcc 运行时（crt0、UART、链接脚本）
test/           测试程序 + singlestep/（Tom Harte 单步测试台，100 万用例 CPU 正确性验证）
tools/kconfig/  Kconfig 构建配置工具
```

## 复用 CPU 核心 / 移植新机器

纯 CPU 用法（无需任何 Machine）：

```cpp
memory mem;                          // 纯 RAM 总线
CentralProcessingUnit cpu(mem);      // 不调用 SetMachine 即为裸机
cpu.reset();
cpu.step();
```

跑新机器：实现 `machine::Machine`（中断/定时器策略）和若干个 `BusDevice`（外设寄存器），
`MapIo` 挂到总线、`SetMachine` 挂到 CPU 即可，参考 `src/machine/atari/`。
