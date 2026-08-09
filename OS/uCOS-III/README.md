# uC/OS-III（68000 模拟器移植）

抢占式实时内核 uC/OS-III V3.08.02（weston-embedded/uC-OS3），以本仓库 uC/OS-II 的 68000 移植为底改造，跑在模拟器裸机上。

## 内容

```
Source/     uC/OS-III V3.08.02 内核源码（上游原样入库）
uC-CPU/     uC-CPU（上游原样；III 的依赖，本移植只用 cpu_core.c/cpu_core.h/cpu_def.h）
uC-LIB/     uC-LIB（上游原样；只用 lib_def.h，给 uC-CPU 提供 DEF_* 等宏）
Cfg/ Ports/ Template/ TLS/ Trace/  上游仓库其余目录（未使用，原样保留）
cpu.h       68000 的 uC-CPU port：CPU_* 类型、大端、栈向下增长、
            临界区方法 STATUS_LOCAL（GCC 内联汇编 move.w SR/ori.w #0x0700 实现）
cpu_cfg.h   uC-CPU 配置：关名字/时间戳/缓存，CPU_CntLeadZeros 用 C 实现
os_cpu.h    68000 移植头：OS_TASK_SW()=TRAP #0、port 汇编函数原型
os_cpu_c.c  68000 移植 C 代码：OSTaskStkInit（III 原型）、OSHighRdyUpdate、port hooks
os_cpu_a.s  68000 移植汇编（GNU as）：OSStartHighRdy/OSCtxSw/OSIntCtxSw/OSTickISR/OSIntExit68K
os_cfg.h    内核配置（只开任务/信号量/互斥锁等演示用到的模块）
os_cfg_app.h 应用侧配置（ISR 栈、idle 栈、tick 率 OS_CFG_TICK_RATE_HZ=100）
app_cfg.h   演示应用配置（任务优先级/栈大小）
app.c       演示应用：Task1(prio4)/Task2(prio5) 周期打印 + Task3(prio6) UART 回显，
            互斥锁串行化 printf
crt0.S      启动代码（清 BSS → newlib 初始化 → main）
uart.c      UART 驱动 + newlib syscall stub
linker.ld   链接脚本：向量表（$7C=节拍 ISR、$80=TRAP #0 切换）
Makefile    构建（m68k-elf-gcc）
```

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
cd OS/uCOS-III
make            # 产出 UCOS3_EMU.bin
```

## 运行

```sh
IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 OS/uCOS-III/UCOS3_EMU.bin
# 若编译时启用了 SDB（默认启用）：进入 SDB 提示符后输入 c 回车，即继续运行
```

- `IRQ_INTERVAL=<指令数>`：每执行这么多条指令触发一次系统节拍 IRQ（越小 tick 越快）
- `IRQ_LEVEL=7`：节拍中断优先级必须为 7 —— 向量固定在链接脚本的 `$7C`（(24+7)*4）；若改用其他级别需同步改 `linker.ld`
- 运行后任务在终端滚动打印；键盘输入会被 Task3 逐行回显（`Task3 (prio 6) echo: "..."`）
- 一键演示（喂 SDB 继续命令 + 3 秒后输入一行测试回显）：

  ```sh
  (printf 'c\n'; sleep 3; printf 'hello ucos3\n'; sleep 3) | \
      IRQ_LEVEL=7 IRQ_INTERVAL=500000 timeout 12 build/68000 OS/uCOS-III/UCOS3_EMU.bin
  ```

- 退出：`Ctrl-C`

典型输出（Task1 每 50 tick、Task2 每 100 tick，交替打印证明抢占与 tick 正常）：

```
uC/OS-III V3.08.02 booting ...
Task1 (prio 4): tick=0 ctx=0
Task2 (prio 5): tick=0 ctx=1
Task1 (prio 4): tick=50 ctx=102
Task1 (prio 4): tick=100 ctx=203
Task2 (prio 5): tick=100 ctx=204
Task3 (prio 6) echo: "hello ucos3"
```

## 移植要点

- **系统节拍**：模拟器的通用周期 IRQ 驱动。中断自动撤除，`OSTickISR` 无需清定时器。
- **上下文切换**：`OS_TASK_SW()` = `TRAP #0`（向量 32 → `$80`），与 uC/OS-II 移植一致；
  任务栈帧 = D0-D7/A0-A6（15 寄存器，movem 按寄存器号升序取数）+ SR + PC + 伪返回地址 + p_arg，
  RTE 后 SP 与 GCC 的 `jsr` 调用帧完全吻合，任务参数从 `4(SP)` 读到。
- **临界区**：III 的临界区由 uC-CPU 负责（`CPU_CRITICAL_ENTER/EXIT` → `CPU_SR_Save/Restore`），
  本移植用 `CPU_CRITICAL_METHOD_STATUS_LOCAL` + GCC 内联汇编实现
  （`move.w %sr,%dn` + `ori.w #0x0700,%sr` 保存并关中断，退出时 `move.w %dn,%sr` 恢复），
  不改栈指针，与 GCC 的 SP 相对寻址无冲突。注意 68000 的 SR 是 16 位，只有 IPL(bit8-10) 有效。
- **OSSched 临界区保护**：`OS_TASK_SW()` 在临界区内执行，TRAP 处理全程 IPL=7，节拍不可能打断切换过程。
- **ISR 退出路径**：C 版 `OSIntExit()` 会在需要切换时 `jsr OSIntCtxSw()`，但此时栈上隔着
  GCC 为 `OSIntExit` 建的栈帧，汇编侧无法用固定偏移找到寄存器帧。因此 `OSTickISR` 保存现场后
  直接 `jmp OSIntExit68K`：纯汇编完成 III 版 `OSIntExit()` 的逻辑（`OSIntNestingCtr--`、
  调度锁检查、被中断现场 IPL 检查、`jsr OS_PrioGetHighest` 找最高优先级），
  需要结构体布局知识的部分（`OSRdyList[]` 索引）交给 C 辅助函数 `OSHighRdyUpdate()`。

## III 与 II 的 port 差异（本移植相对 OS/uCOS-II 的改动）

- **依赖**：III 还需要 uC-CPU（cpu_core：临界区抽象 + `CPU_CntLeadZeros`，`os_prio.c` 的优先级
  位图查找依赖它）和 uC-LIB 的 `lib_def.h`；II 无此依赖。
- **数据类型**：II 用 `INT8U/INT16U/INT32U/OS_STK`（16 位栈单元）；III 用 `CPU_INT08U/.../CPU_STK`
  （本移植 CPU_STK=32 位），栈大小单位从 2 字节变 4 字节。
- **OSTaskStkInit 原型**：II 是 `(task, pdata, ptos, opt)`；III 是
  `(p_task, p_arg, p_stk_base, p_stk_limit, stk_size, opt)`——传栈底+长度而不是栈顶，
  栈顶由 port 自己算。另外 III 的伪返回地址指向 `OS_TaskReturn`（任务误返回时走
  `OSTaskReturnHook` + 自动删除任务），II 填任务入口。
- **变量改名**：`OSTCBCur/OSTCBHighRdy` → `OSTCBCurPtr/OSTCBHighRdyPtr`；
  `OSIntNesting/OSLockNesting` → `OSIntNestingCtr/OSSchedLockNestingCtr`；
  `OSCtxSwCtr` → `OSTaskCtxSwCtr`；就绪表 `OSRdyGrp/OSRdyTbl/OSTCBPrioTbl` →
  `OSRdyList[]` + `OS_PrioGetHighest()`（C 函数，用 `CPU_CntLeadZeros`）。
- **OSStartHighRdy**：II 里要置 `OSRunning=TRUE`；III 的 `OSStart()` 已在 C 侧设好
  `OSRunning/OSPrioCur/OSTCBCurPtr`，port 只需恢复现场。
- **OSTickISR**：III 标准流程是 `OSIntEnter()` + `OSTimeTick()` + `OSIntExit()`；
  II 是手动 `OSIntNesting++` + `OSTimeTick()`。本移植 ISR 退出仍走汇编 `OSIntExit68K`
  （理由同上），但入口改用 `jsr OSIntEnter`。
- **hooks**：II 由 `OS_CPU_HOOKS_EN` 控制；III 的 port hooks 无条件需要
  （`OSInitHook/OSTaskCreateHook/OSTaskDelHook/OSTaskReturnHook/OSTaskSwHook/OSTimeTickHook` 等），
  `OS_CFG_APP_HOOKS_EN` 只控制应用层钩子（本移植关闭，无需 os_app_hooks.c）。
- **配置头**：III 需要 `os_cfg.h`（功能开关）+ `os_cfg_app.h`（ISR 栈、tick 率、idle/stat/tmr
  任务参数，被 `Source/os_cfg_app.c` 用来定义 `OSCfg_*` 常量，必须参与编译）。
- **优先级**：III 允许任意数量优先级（`OS_CFG_PRIO_MAX`，本移植 64），同一优先级可挂多个任务；
  idle 任务固定占 `OS_CFG_PRIO_MAX-1`（本演示用 prio 4/5/6）。
