# RTEMS（68000 模拟器移植）

RTEMS 6.1（master，gitlab.rtems.org/rtems/rtos/rtems.git，commit 47ffb32）裁剪移植。
本机**没有 RTEMS 专用工具链**（m68k-rtems*-gcc 均不存在），因此绕过 waf 构建系统，
用 m68k-elf-gcc 直接编译 cpukit 核心子集（score + sapi + rtems + m68k CPU 口）
加手写最简 BSP。

## 现状

- ✅ RTEMS 执行体初始化全程跑通：内存描述 → 工作区堆 → 用户扩展 → 数据结构
  → 经典任务管理器 → idle 任务 → 时钟驱动安装 → Init 任务创建/启动。
- ✅ 任务创建/调度/上下文切换工作正常：Init 创建并启动 Task-A / Task-B，两个
  任务均运行并用 newlib printf 经 UART 打印。
- ⚠️ **需要修复模拟器 CPU 标志位 bug 才能看到上述结果**（见"卡点"）。
- ⚠️ 残余问题：第一个时钟节拍 ISR 完整执行（timecounter/watchdog 处理正常返回），
  但之后不再有后续节拍，系统停在 idle——未在时间预算内定位，疑似同族标志位
  问题（NEGX/ROXL/ROXR 等 68k 特殊标志语义未逐一核验）。

**验证输出**（在仅修复 ADDX/SUBX Z 标志的模拟器私有构建上）：

```
*** RTEMS 6.1 on 68000 simulator ***
Init: tasks started, deleting myself
[Task-A] hello 0 (ticks since boot: 0)
[Task-B] hello 0 (ticks since boot: 0)
（此后无新输出：后续节拍不再触发，见卡点）
```

原版模拟器上：镜像加载、SDB 提示正常，客机无任何 UART 输出
（调度器 heir 更新被标志位 bug 跳过，Init 永远不被调度，停在 idle 死循环）。

## 构建

```sh
cd OS/rtems && make     # 产出 RTEMS_EMU.bin（依赖 m68k-elf-gcc，同 uCOS-II 移植）
```

编译范围：`rtems-src/cpukit` 的 `score/src`（含 contrib/kern_tc.c、cpu/m68k）、
`sapi/src`、`rtems/src`，加 libcsupport/dev/libmd/base64 的最小集
（printk 族、assoc、_IO_Vprintf、SHA256）。排除 SMP/多处理/CBS/SPARC 专用文件
（Makefile 里有逐条注释）。砍掉：文件系统（IMFS）、POSIX、termios、网络、libblock。
链接用普通归档语义 + `-u _Thread_Create_idle` 强拉（不能 --whole-archive：
`rtems/src/tasks.c` 等的默认对象信息定义与 confdefs 生成的定义冲突）。

## 运行

```sh
printf 'c\n' | IRQ_LEVEL=7 IRQ_INTERVAL=500000 timeout 60 build/68000 OS/rtems/RTEMS_EMU.bin
```

（SDB 提示符后喂 `c` 继续；IRQ_LEVEL=7 对应自动向量 31 = `$7C`，链接脚本已预置。）

## 目录

```
rtems-src/    上游 RTEMS（sparse checkout 的 cpukit，已去 .git；仅 1 处修改，见下）
bsp/          crt0.S（向量/启动/中断桩）、start.c（BSP 胶水）、uart.c（UART+syscall）、bsp.h
app/init.c    hello 应用：Init + Task-A/B 交替打印（confdefs 配置在文件尾部）
include/      手工替代 waf/RTEMS-newlib 的生成头与补丁头（见下）
linker.ld     向量表 + RTEMS linker set + .noinit 段处理
Makefile      绕过 waf 的直接构建
```

## 移植要点

- **启动模型**：RTEMS 6 的 `rtems_initialize_executive()` 遍历 `_Sysinit` linker set
  （`.rtemsroset._Sysinit.*`），链接脚本必须 `KEEP (*(SORT(.rtemsroset.*)))`
  （`.rtemsrwset` 同理）。BSP 以 `RTEMS_SYSINIT_ITEM` 挂自己的内存初始化。
- **内存**：BSP 提供 `_Memory_Get()`（`_end`~16MiB 单区）和
  `_Workspace_Handler_initialization()`（调 `_Workspace_Initialize_for_one_area()`）。
  C 堆 sbrk 与工作区共用该区剩余部分（bsp/uart.c）。
- **大坑：`.noinit.rtems.*` 段**。RTEMS 6 把对象控制块/线程队列头（如
  `_RTEMS_tasks_Heads`）放在 `.noinit.rtems.content.*`（NOBITS）段；链接脚本若不
  吸收它们，会落在 `_end` 之后与堆区重叠，任务管理器初始化时写花堆空闲链表
  （表现为第二次工作区分配失败、`INTERNAL_ERROR_RTEMS_INIT_TASK_CREATE_FAILED`）。
- **m68000 无 VBR**（M68K_HAS_VBR=0）：`_ISR_Handler` 要求栈顶压入格式/向量字。
  crt0.S 提供 `_rtems_tick_stub`（`move.w #(31<<2),-(sp); jmp _ISR_Handler`），
  链接脚本把 `$7C` 指向它；编译加 `-D_VBR=0xFFFFFFFF` 使 cpu.c 的
  `m68k_get_vbr()` 走"向量表在 ROM"分支（不改向量表，只填 `_ISR_Vector_table`）。
- **时钟驱动**：`_Clock_Initialize()`（confdefs 在 DEVICE_DRIVERS 阶段调用）里
  `rtems_timecounter_simple_install()` 安装软件计数器（每节拍 +1），ISR 调
  `rtems_timecounter_simple_upcounter_tick()`；`rtems_interrupt_catch` 挂向量 31。
- **clock tick 之外**：`_CPU_Counter_*` 桩、`_RTEMS_version`、
  `_CPU_Thread_Idle_body`、`bsp_fatal_extension`（`BSP_INITIAL_EXTENSION`，
  否则 confdefs 不生成初始扩展表而 userext.c 无条件引用）、`_TOD_mktime`
  （上游由 RTEMS 补丁版 newlib 提供，这里精简实现）均在 bsp/start.c。
- **原版 newlib 差异**（m68k-elf-newlib 4.6 无 RTEMS 补丁）：
  - `include/sys/lock.h` 为**混合 shim**：保留原版哑锁（`_LOCK_T=int`，与已安装
    libc.a 的 FILE 布局一致），追加 RTEMS 的 `_Mutex_Control`/`_Condition_Control` 等
    类型与原型（实现在 cpukit，随库链接）。
  - 从 newlib 源码 `libc/sys/rtems/include/` 拷入：`sys/{cpuset,_cpuset,_bitset,bitset,
    ioccom,filio,ioctl,ttycom,ttydefaults,uio,_uio,_iovec,_winsize,_termios,param,
    syslimits}.h`、`termios.h`、`limits.h`、`machine/{_bitcount,_libatomic,_types,types}.h`。
  - `include/rtems/score/cpuopts.h`：waf 生成物的手工替代（最小 UP 配置 + 版本宏）；
    `include/version-vc-key.h` 同理（空）。
  - 编译加 `-D__rtems__`（RTEMS 工具链 gcc 内置）和 `-D__RTEMS_SIZEOF_*__`
    （RTEMS 补丁版 GCC 内置的类型尺寸宏，按本移植头文件组合给出）。
  - GCC16 默认 gnu23 把隐式声明/指针不匹配升为 error：用 `-std=gnu17` +
    `-Wno-error=incompatible-pointer-types`（kern_tc.c 的 u_int*/uint32_t* 双关，
    m68k 下同宽）。
- **对上游源码的唯一修改**：`rtems-src/cpukit/score/cpu/m68k/cpu.c`
  `_CPU_ISR_install_raw_handler()` 无-VBR 分支的向量表写入类型错误
  （`interrupt_table[vector] = &_CPU_ISR_jump_table[vector]` 结构体/指针不匹配——
  该分支自 m68302 BSP 移除后多年未编译，已腐化），改为按 32 位函数指针写入。

## 卡点（需要模拟器修复）

**ADDX/SUBX 的 Z 标志语义错误**（`src/CentralProcessingUnit.cpp`，两种寻址形式）：
真机 68000 的 ADDX/SUBX **只清不置** Z（结果非零则清 Z，结果为零保持原 Z），
多精度比较靠这个工作；当前实现 `SetNZ()` 无条件按结果写 Z。
后果：`sub.l + subx.l + bls` 的 64 位无符号比较差分错——RTEMS 调度器
`_Scheduler_uniprocessor_Unblock` 的 heir 更新被跳过，Init 任务永远等不到调度。
最小复现（/tmp/xtest/t2.S，d1=510,d3=2,d0=d2=0，`sub.l;d3,d1;subx.l d2,d0;bls`）：
真机不跳，当前模拟器跳。

修复方法（已在 /tmp/68000fix 私有构建验证，未改动本仓库 src/）：
把 ADDX/SUBX 四处 `SetNZ(R.value)` 改为
`SetFlag(1, (R.value & Sign) != 0); if (R.value != 0) SetFlag(2, false);`。
注意同族的 NEGX/ROXL/ROXR/ABCD/SBCD 也有"Z 只清不置"语义，建议一并核查。

**残余问题**：修 Z 之后，首个节拍 ISR 正常处理并返回，但后续节拍不再触发
（IRQ 线应保持、IPL 应已随 RTE 恢复——未定位完）。可能仍与标志位细节有关，
也可能另有中断路径问题，需要继续调。

## 下一步

1. 修掉模拟器 ADDX/SUBX（及同族指令）的 Z 标志后合入 src/，用本目录镜像回归。
2. 定位"首个节拍后无后续节拍"：可在 ISR 出口与 idle 环加输出来圈定
   （本人调试用法已验证有效，提交前已清理）。
3. 之后可加：时钟节拍下 `rtems_task_wake_after()` 周期唤醒验证、UART 输入
   驱动、termios 控制台（需补 IMFS 或自注册驱动表）。
