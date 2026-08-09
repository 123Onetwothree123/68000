|********************************************************************************************************
|                                              uC/OS-III
|                                        The Real-Time Kernel
|
|                                    68000 Specific assembly code
|                                         GNU/m68k-elf
|
| File         : os_cpu_a.s
| 说明         : 以本仓库 uC/OS-II 的 os_cpu_a.s 为底改造（符号换成 III 的命名）。
|                任务栈帧（OSTaskStkInit 建立的初始帧，恢复时 movem 按寄存器号升序取数）：
|                    SP+ 0 .. +59   D0-D7, A0-A6（15 个寄存器，60 字节）
|                    SP+60          任务初始 SR
|                    SP+62          任务入口 PC
|                    SP+66          伪返回地址 = OS_TaskReturn
|                    SP+70          p_arg
|********************************************************************************************************

    .text
    .globl  OSStartHighRdy
    .globl  OSCtxSw
    .globl  OSIntCtxSw
    .globl  OSTickISR
    .globl  OSIntExit68K

|********************************************************************************************************
|                               START HIGHEST PRIORITY TASK READY-TO-RUN
| OSStart() 调用：OSRunning/OSPrioCur/OSTCBCurPtr 已由 C 代码 OSStart() 设置，
| 这里只需切到最高优先级任务。
|********************************************************************************************************

OSStartHighRdy:
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdyPtr,%a0     | 取最高优先级就绪任务 TCB
    move.l  (%a0),%a7               | 恢复任务栈指针（StkPtr 是 OS_TCB 第一个成员）
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 进入任务（SR/PC/p_arg 由 RTE 与调用帧衔接）

|********************************************************************************************************
|                                       TASK LEVEL CONTEXT SWITCH
| TRAP #0 处理（向量 32 位于 0x80）。OSSched() 在临界区内调用 OS_TASK_SW()，
| 因此进入本处理时 IPL=7，系统节拍不可能在切换过程中打断。
|********************************************************************************************************

OSCtxSw:
    movem.l %a0-%a6/%d0-%d7,-(%a7)  | 保存当前任务寄存器（A6 先压最高地址，D0 最后压最低地址）
    move.l  OSTCBCurPtr,%a0
    move.l  %a7,(%a0)               | OSTCBCurPtr->StkPtr = SP
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdyPtr,%a0
    move.l  %a0,OSTCBCurPtr         | OSTCBCurPtr = OSTCBHighRdyPtr
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    move.l  (%a0),%a7               | 恢复新任务栈指针
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 回到任务

|********************************************************************************************************
|                                      INTERRUPT LEVEL CONTEXT SWITCH
| 由 C 代码 OSIntExit() 以 jsr 调用（栈上有返回地址）。
| 本移植的 ISR（OSTickISR）直接跳 OSIntExit68K，不走这里；保留以兼容 C 侧 OSIntExit()。
|********************************************************************************************************

OSIntCtxSw:
    adda.l  #10,%a7                 | 跳过返回地址(4) + SR(2) + PC(4)，SP 指向寄存器区
    move.l  OSTCBCurPtr,%a1
    move.l  %a7,(%a1)               | OSTCBCurPtr->StkPtr = SP
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdyPtr,%a1
    move.l  %a1,OSTCBCurPtr         | OSTCBCurPtr = OSTCBHighRdyPtr
    move.l  (%a1),%a7
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 回到任务

|********************************************************************************************************
|                           INTERRUPT EXIT FUNCTION
| 描述 : ISR 必须以 bra/jmp 进入（无返回地址），完成后由这里收尾。
|        作用等同 C 代码 OSIntExit()，但全程汇编，不依赖被调用 C 函数的栈帧布局。
|
| 入口栈帧（ISR 已 movem 压栈后）：
|                    SP+ 0 .. +59   D0-D7, A0-A6
|                    SP+60          被中断现场的 SR
|                    SP+62          被中断现场的 PC
|
| 逻辑 : OSIntNestingCtr 减到 0 且调度器未锁时，若被中断的是任务（其 SR 的 IPL=0）
|        且有更高优先级任务就绪，则直接切换；否则原样恢复。
|********************************************************************************************************

OSIntExit68K:
    tst.b   OSIntNestingCtr
    beq   OSIntExit68K_1            | 未经 OSIntEnter（理论上不发生）：直接恢复
    subq.b  #1,OSIntNestingCtr      | OSIntNestingCtr--
    bne   OSIntExit68K_1
    tst.b   OSSchedLockNestingCtr   | 调度器未锁？
    bne   OSIntExit68K_1

    move.w  60(%a7),%d0             | 被中断现场的 SR
    and.w   #0x0700,%d0             | 被中断的是 ISR（IPL != 0）则不在此切换
    bne   OSIntExit68K_1

    jsr     OS_PrioGetHighest       | d0.b = 最高就绪优先级
    move.b  %d0,OSPrioHighRdy
    cmp.b   OSPrioCur,%d0           | 没有更高优先级任务则原样返回
    beq   OSIntExit68K_1

    jsr     OSHighRdyUpdate         | C：OSTCBHighRdyPtr = OSRdyList[OSPrioHighRdy].HeadPtr;
                                    |    OSTaskCtxSwCtr++
    move.l  OSTCBCurPtr,%a0
    move.l  %a7,(%a0)               | OSTCBCurPtr->StkPtr = SP
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdyPtr,%a0
    move.l  %a0,OSTCBCurPtr         | OSTCBCurPtr = OSTCBHighRdyPtr
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    move.l  (%a0),%a7               | 恢复新任务栈指针

OSIntExit68K_1:
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 回到任务或内层 ISR

|********************************************************************************************************
|                                           SYSTEM TICK ISR
| 描述 : 系统节拍中断处理。模拟器的周期 IRQ（IRQ_LEVEL=7，向量 31 位于 0x7C）自动撤除，
|        无需清定时器。68000 的自动向量 IRQ 进入时 IPL 已被 CPU 抬到 7，
|        这里显式 ORI 一次，保证语义不依赖入口 IPL。
|********************************************************************************************************

OSTickISR:
    or.w    #0x0700,%sr             | 关闭全部中断
    movem.l %a0-%a6/%d0-%d7,-(%a7)  | 保存现场
    jsr     OSIntEnter              | OSIntNestingCtr++
    jsr     OSTimeTick              | uC/OS-III 节拍更新
    jmp     OSIntExit68K            | 跳转（不是调用）退出 ISR
