/*
*********************************************************************************************************
*                                               uC/OS-II
*                                        The Real-Time Kernel
*
*                            (c) Copyright 2000, Jean J. Labrosse, Weston, FL
*                                          All Rights Reserved
*
*                                          M68000 Specific code
*                                              GNU/m68k-elf
*
* File         : OS_CPU.H
* By           : Jean J. Labrosse, Peter J. Fondse
* 修改         : 移植到 GNU 汇编/GCC（68000 模拟器）
*********************************************************************************************************
*/

/*
*********************************************************************************************************
*                                              DATA TYPES
*********************************************************************************************************
*/

typedef unsigned char  BOOLEAN;
typedef unsigned char  INT8U;                    /* Unsigned  8 bit quantity                           */
typedef signed   char  INT8S;                    /* Signed    8 bit quantity                           */
typedef unsigned short INT16U;                   /* Unsigned 16 bit quantity                           */
typedef signed   short INT16S;                   /* Signed   16 bit quantity                           */
typedef unsigned int   INT32U;                   /* Unsigned 32 bit quantity                           */
typedef signed   int   INT32S;                   /* Signed   32 bit quantity                           */
typedef float          FP32;                     /* Single precision floating point                    */
typedef double         FP64;                     /* Double precision floating point                    */

#define BYTE           INT8S                     /* Define data types for backward compatibility ...   */
#define UBYTE          INT8U                     /* ... to uC/OS V1.xx                                 */
#define WORD           INT16S
#define UWORD          INT16U
#define LONG           INT32S
#define ULONG          INT32U

typedef unsigned short OS_STK;                   /* Each stack entry is 16-bit wide                    */

/*
*********************************************************************************************************
*                                           Motorola 68000
*
* Method #1:  Disable/Enable interrupts using simple instructions.  After critical section, interrupts
*             will be enabled even if they were disabled before entering the critical section.
*             ORI/ANDI 到 SR 不改栈，GCC 下最安全（方法 2 的 MOVE SR,-(SP) 会临时移动栈指针，
*             与 GCC 的 SP 相对寻址冲突）。
*             ANDI #$F8FF 只清 IPL 位（bit8-10），保留 S 位（任务全程监督模式）。
*********************************************************************************************************
*/
#define  OS_CRITICAL_METHOD    1

#if      OS_CRITICAL_METHOD == 1
#define  OS_ENTER_CRITICAL()  asm volatile("ori.w  #0x0700,%sr")    /* 关中断：IPL = 7             */
#define  OS_EXIT_CRITICAL()   asm volatile("andi.w #0xF8FF,%sr")    /* 开中断：IPL = 0，保留 S 位   */
#endif

#define  OS_TASK_SW()         asm volatile("trap #0")                /* 软中断进入 OSCtxSw()        */

#define  OS_STK_GROWTH        1                                      /* 68000 栈向下增长             */

#define  OS_INITIAL_SR        0x2000                                 /* 监督模式 + IPL=0             */

/*
*********************************************************************************************************
*                                            PROTOTYPES
*********************************************************************************************************
*/

void OSStartHighRdy(void);
void OSIntCtxSw(void);
void OSCtxSw(void);
void OSTickISR(void);
