/*
*********************************************************************************************************
*                                              uC/OS-III
*                                        The Real-Time Kernel
*
*                                        68000 Specific C code
*                                         GNU/m68k-elf
*
* File     : os_cpu_c.c
* Notes    : 68000 移植 C 代码：OSTaskStkInit + port hooks。
*            栈帧布局（恢复时 movem.l (A7)+,A0-A6/D0-D7 按寄存器号升序取数）：
*                [ 0] D0..D7、A0..A6 共 15 个寄存器（60 字节）
*                [60] 初始 SR（监督模式 + IPL=0）
*                [62] 任务入口 PC
*                [66] 伪返回地址 = OS_TaskReturn（任务永不返回；万一返回则由内核清理）
*                [70] p_arg —— RTE 后 SP 指向此处，与 GCC 的 jsr 调用帧完全一致，
*                     任务从 4(SP) 读到第一个参数
*********************************************************************************************************
*/

#define   OS_CPU_GLOBALS

#include "os.h"


/*
*********************************************************************************************************
*                                        INITIALIZE A TASK'S STACK
*
* Description: This function is called by OSTaskCreate() to initialize the stack frame of the task being
*              created.  This function is highly processor specific.
*
* Arguments  : p_task       is a pointer to the task code
*
*              p_arg        is a pointer to a user supplied data area that will be passed to the task
*                           when the task first executes.
*
*              p_stk_base   is a pointer to the base (LOWEST address) of the task stack.
*
*              p_stk_limit  is a pointer to the stack limit (unused in this port: redzone disabled).
*
*              stk_size     is the size of the task stack in number of CPU_STK elements.
*
*              opt          specifies options (unused in this port).
*
* Returns    : Always returns the location of the new top-of-stack once the processor registers have
*              been placed on the stack in the proper order.
*
* Note(s)    : 1) The initial SR runs the task in SUPERVISOR mode with IPL=0.
*              2) 栈帧布局见文件头注释；与 uC/OS-II 移植一致，仅多把伪返回地址
*                 指向 OS_TaskReturn（III 特性：任务误返回时调用 OSTaskReturnHook + 删除任务）。
*********************************************************************************************************
*/

CPU_STK  *OSTaskStkInit (OS_TASK_PTR    p_task,
                         void          *p_arg,
                         CPU_STK       *p_stk_base,
                         CPU_STK       *p_stk_limit,
                         CPU_STK_SIZE   stk_size,
                         OS_OPT         opt)
{
    CPU_INT32U  *pstk32;
    CPU_INT16U  *pstk16;


    (void)p_stk_limit;                                      /* Redzone 未启用，未用                                 */
    (void)opt;                                              /* 'opt' is not used, prevent warning                   */
                                                            /* 栈顶 = base + size，按 32 位对齐                     */
    pstk32    = (CPU_INT32U *)((CPU_INT32U)(p_stk_base + stk_size) & 0xFFFFFFFCL);
                                                            /* -- SIMULATE CALL TO FUNCTION WITH ARGUMENT -- */
    *--pstk32 = (CPU_INT32U)p_arg;                          /*    p_arg                                      */
    *--pstk32 = (CPU_INT32U)OS_TaskReturn;                  /*    伪返回地址（任务误返回 -> OS_TaskReturn）    */
                                                            /* ------ SIMULATE INTERRUPT STACK FRAME ------- */
    *--pstk32 = (CPU_INT32U)p_task;                         /*    任务入口 PC                                */
    pstk16    = (CPU_INT16U *)pstk32;                       /* Switch to 16-bit wide stack                   */
    *--pstk16 = (CPU_INT16U)0x2000;                         /*    初始 SR：监督模式 + IPL=0                  */
    pstk32    = (CPU_INT32U *)pstk16;                       /* Switch to 32-bit wide stack                   */
                                                            /* ------- SAVE ALL PROCESSOR REGISTERS -------- */
    *--pstk32 = (CPU_INT32U)0x00A600A6L;                    /* Register A6                                   */
    *--pstk32 = (CPU_INT32U)0x00A500A5L;                    /* Register A5                                   */
    *--pstk32 = (CPU_INT32U)0x00A400A4L;                    /* Register A4                                   */
    *--pstk32 = (CPU_INT32U)0x00A300A3L;                    /* Register A3                                   */
    *--pstk32 = (CPU_INT32U)0x00A200A2L;                    /* Register A2                                   */
    *--pstk32 = (CPU_INT32U)0x00A100A1L;                    /* Register A1                                   */
    *--pstk32 = (CPU_INT32U)0x00A000A0L;                    /* Register A0                                   */
    *--pstk32 = (CPU_INT32U)0x00D700D7L;                    /* Register D7                                   */
    *--pstk32 = (CPU_INT32U)0x00D600D6L;                    /* Register D6                                   */
    *--pstk32 = (CPU_INT32U)0x00D500D5L;                    /* Register D5                                   */
    *--pstk32 = (CPU_INT32U)0x00D400D4L;                    /* Register D4                                   */
    *--pstk32 = (CPU_INT32U)0x00D300D3L;                    /* Register D3                                   */
    *--pstk32 = (CPU_INT32U)0x00D200D2L;                    /* Register D2                                   */
    *--pstk32 = (CPU_INT32U)0x00D100D1L;                    /* Register D1                                   */
    *--pstk32 = (CPU_INT32U)0x00D000D0L;                    /* Register D0                                   */
    return ((CPU_STK *)pstk32);                             /* Return pointer to new top-of-stack            */
}


/*
*********************************************************************************************************
*                              HIGHEST-READY UPDATE (called from OSIntExit68K)
*
* Description: OSIntExit68K（汇编）已算好 OSPrioHighRdy 且确认需要中断级切换后，
*              调用本函数完成需要结构体布局知识的部分（OSRdyList[] 索引）。
*
* Arguments  : none
*
* Note(s)    : 1) 调用时 IPL=7。
*********************************************************************************************************
*/

void  OSHighRdyUpdate (void)
{
    OSTCBHighRdyPtr = OSRdyList[OSPrioHighRdy].HeadPtr;     /* Get highest priority task ready-to-run               */
#if ((OS_CFG_TASK_PROFILE_EN > 0u) || (OS_CFG_DBG_EN > 0u))
    OSTaskCtxSwCtr++;                                       /* Keep track of the total number of ctx switches       */
#endif
}


/*
*********************************************************************************************************
*                                             PORT HOOKS
*
* III 的 port hooks 由内核无条件调用（OS_CFG_APP_HOOKS_EN 只控制 Idle/Stat 钩子）。
*********************************************************************************************************
*/

void  OSInitHook (void)
{
}


void  OSIdleTaskHook (void)
{
}


void  OSStatTaskHook (void)
{
}


void  OSTaskCreateHook (OS_TCB *p_tcb)
{
    (void)p_tcb;
}


void  OSTaskDelHook (OS_TCB *p_tcb)
{
    (void)p_tcb;
}


void  OSTaskReturnHook (OS_TCB *p_tcb)
{
    (void)p_tcb;
}


void  OSTaskSwHook (void)
{
}


void  OSTimeTickHook (void)
{
}
