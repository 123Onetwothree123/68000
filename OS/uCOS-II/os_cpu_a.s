|********************************************************************************************************
|                                               uC/OS-II
|                                         The Real-Time Kernel
|
|                            (c) Copyright 1999, Jean J. Labrosse, Weston, FL
|                                          All Rights Reserved
|
|
|                                     68000 Specific assembly code
|                                           GNU/m68k-elf
|
| File         : OS_CPU_A.S
| By           : Jean J. Labrosse, Peter J. Fondse
| 修改         : IDE68K 语法 -> GNU as 语法（无下划线符号、%d/%a 寄存器名、| 注释）
|
| 说明         : 任务栈帧（OSTaskStkInit 建立的初始帧，恢复时 movem 按寄存器号升序取数）：
|                    SP+ 0 .. +59   D0-D7, A0-A6（15 个寄存器，60 字节）
|                    SP+60          任务初始 SR
|                    SP+62          任务入口 PC
|                    SP+66          伪返回地址（任务永不返回）
|                    SP+70          pdata
|********************************************************************************************************

    .text
    .globl  OSStartHighRdy
    .globl  OSCtxSw
    .globl  OSIntCtxSw
    .globl  OSTickISR
    .globl  OSIntExit68K

|********************************************************************************************************
|                               START HIGHEST PRIORITY TASK READY-TO-RUN
| OSStart() 调用：完成多任务启动前初始化，切换到最高优先级任务。
|********************************************************************************************************

OSStartHighRdy:
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    addq.b  #1,OSRunning            | OSRunning = TRUE
    move.l  OSTCBHighRdy,%a0        | 取最高优先级就绪任务 TCB
    move.l  (%a0),%a7               | 恢复任务栈指针
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 进入任务（SR/PC/pdata 由 RTE 与调用帧衔接）

|********************************************************************************************************
|                                       TASK LEVEL CONTEXT SWITCH
| TRAP #0 处理（向量 32 位于 0x80）。OS_Sched() 在临界区内调用 OS_TASK_SW()，
| 因此进入本处理时 IPL=7，系统节拍不可能在切换过程中打断。
|********************************************************************************************************

OSCtxSw:
    movem.l %a0-%a6/%d0-%d7,-(%a7)  | 保存当前任务寄存器（A6 先压最高地址，D0 最后压最低地址）
    move.l  OSTCBCur,%a0
    move.l  %a7,(%a0)               | OSTCBCur->OSTCBStkPtr = SP
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    move.l  OSTCBHighRdy,%a0
    move.l  %a0,OSTCBCur            | OSTCBCur = OSTCBHighRdy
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
    move.l  OSTCBCur,%a1
    move.l  %a7,(%a1)               | OSTCBCur->OSTCBStkPtr = SP
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdy,%a1
    move.l  %a1,OSTCBCur            | OSTCBCur = OSTCBHighRdy
    move.l  (%a1),%a7
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 回到任务

|********************************************************************************************************
|                           INTERRUPT EXIT FUNCTION
| 描述 : ISR 必须以 bra/jmp 进入（无返回地址），完成后由这里收尾。
|
| 入口栈帧（ISR 已 movem 压栈后）：
|                    SP+ 0 .. +59   D0-D7, A0-A6
|                    SP+60          被中断现场的 SR
|                    SP+62          被中断现场的 PC
|
| 逻辑 : OSIntNesting 减到 0 且调度器未锁时，若被中断的是任务（其 SR 的 IPL=0）
|        且有更高优先级任务就绪，则直接切换；否则原样恢复。
|********************************************************************************************************

OSIntExit68K:
    subq.b  #1,OSIntNesting         | OSIntNesting--
    bne   OSIntExit68K_1
    tst.b   OSLockNesting           | 调度器未锁？
    bne   OSIntExit68K_1

    move.w  60(%a7),%d0             | 被中断现场的 SR
    and.w   #0x0700,%d0             | 被中断的是 ISR（IPL != 0）则不在此切换，
    bne   OSIntExit68K_1          | 由最外层 ISR 的退出统一处理

    lea     OSUnMapTbl,%a0          | y = OSUnMapTbl[OSRdyGrp]
    clr.l   %d0
    move.b  OSRdyGrp,%d0
    move.b  (%a0,%d0.l),%d1
    lea     OSRdyTbl,%a0            | OSRdyTbl[y]
    move.b  (%a0,%d1.l),%d0
    lea     OSUnMapTbl,%a0
    lea     (%a0,%d0.l),%a0
    move.b  %d1,%d0                 | OSPrioHighRdy = (y << 3) + OSUnMapTbl[OSRdyTbl[y]]
    lsl.b   #3,%d0
    add.b   (%a0),%d0
    move.b  %d0,OSPrioHighRdy

    cmp.b   OSPrioCur,%d0           | 没有更高优先级任务则原样返回
    beq   OSIntExit68K_1

    lea     OSTCBPrioTbl,%a0        | OSTCBHighRdy = OSTCBPrioTbl[OSPrioHighRdy]
    clr.l   %d1
    move.b  %d0,%d1
    lsl.l   #2,%d1
    move.l  (%a0,%d1.l),OSTCBHighRdy
    addq.l  #1,OSCtxSwCtr           | 切换计数器 +1

    move.l  OSTCBCur,%a0            | OSTCBCur->OSTCBStkPtr = SP
    move.l  %a7,(%a0)
    jsr     OSTaskSwHook            | 用户上下文切换钩子
    move.l  OSTCBHighRdy,%a0
    move.l  %a0,OSTCBCur            | OSTCBCur = OSTCBHighRdy
    move.b  OSPrioHighRdy,OSPrioCur | OSPrioCur = OSPrioHighRdy
    move.l  (%a0),%a7               | 恢复新任务栈指针

OSIntExit68K_1:
    movem.l (%a7)+,%a0-%a6/%d0-%d7  | 恢复全部寄存器
    rte                             | 回到任务或内层 ISR

|********************************************************************************************************
|                                           SYSTEM TICK ISR
| 描述 : 系统节拍中断处理。模拟器的周期 IRQ（IRQ_LEVEL=7，向量 31 位于 0x7C）自动撤除，
|        无需像真实硬件那样清定时器，故没有 _Timer_ISR 调用。
|********************************************************************************************************

OSTickISR:
    or.w    #0x0700,%sr             | 关闭全部中断
    addq.b  #1,OSIntNesting         | OSIntNesting++（不得调用 OSIntEnter）
    movem.l %a0-%a6/%d0-%d7,-(%a7)  | 保存现场
    jsr     OSTimeTick              | uC/OS-II 节拍更新
    bra     OSIntExit68K            | 跳转（不是调用）退出 ISR
