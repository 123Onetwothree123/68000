/* uC/OS-II 68000 模拟器演示应用
 *
 * 三个任务：
 *   Task1（优先级 1）：每 50 tick 打印一次
 *   Task2（优先级 2）：每 100 tick 打印一次
 *   Task3（优先级 3）：UART 回显任务，把终端输入逐行回显
 *
 * 系统节拍由模拟器周期 IRQ 驱动：
 *   IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 UCOS_EMU.bin
 */
#include "ucos_ii.h"
#include <stdarg.h>
#include <stdio.h>

/* 来自 uart.c（newlib syscall stub 同文件） */
int uart_poll(void);
int uart_getchar(void);

#define TASK1_PRIO 1
#define TASK2_PRIO 2
#define TASK3_PRIO 3

#define TASK1_STK_SIZE 2048 /* OS_STK 为 16 位宽，2048 项 = 4KB */
#define TASK2_STK_SIZE 2048
#define TASK3_STK_SIZE 1024

static OS_STK Task1Stk[TASK1_STK_SIZE];
static OS_STK Task2Stk[TASK2_STK_SIZE];
static OS_STK Task3Stk[TASK3_STK_SIZE];

static OS_EVENT *PrintLock; /* 互斥锁串行化 printf，避免输出交错 */

static void PrintfLocked(const char *fmt, ...)
{
    va_list ap;
    OSMutexPend(PrintLock, 0, OS_ERR_NONE);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    OSMutexPost(PrintLock);
}

static void Task1(void *pdata)
{
    (void)pdata;
    for (;;)
    {
        PrintfLocked("Task1 (prio 1): tick=%lu ctx=%lu\n", OSTimeGet(), OSCtxSwCtr);
        OSTimeDly(50); /* 挂起 50 tick */
    }
}

static void Task2(void *pdata)
{
    (void)pdata;
    for (;;)
    {
        PrintfLocked("Task2 (prio 2): tick=%lu ctx=%lu\n", OSTimeGet(), OSCtxSwCtr);
        OSTimeDly(100); /* 挂起 100 tick */
    }
}

static void Task3(void *pdata)
{
    (void)pdata;
    char buf[64];
    int n = 0;
    for (;;)
    {
        if (uart_poll())
        {
            char c = (char)uart_getchar();
            if (c == '\r' || c == '\n')
            {
                buf[n] = '\0';
                PrintfLocked("Task3 (prio 3) echo: \"%s\"\n", buf);
                n = 0;
            }
            else if (n < (int)sizeof(buf) - 1)
            {
                buf[n++] = c;
            }
        }
        OSTimeDly(1); /* 让出 CPU，等下一 tick */
    }
}

int main(void)
{
    OSInit(); /* uC/OS-II 初始化 */

    PrintLock = OSMutexCreate(0, OS_ERR_NONE);
    if (PrintLock == (OS_EVENT *)0)
    {
        printf("OSMutexCreate failed\n");
        return 1;
    }

    if (OSTaskCreate(Task1, (void *)0, &Task1Stk[TASK1_STK_SIZE - 1], TASK1_PRIO) != OS_ERR_NONE ||
        OSTaskCreate(Task2, (void *)0, &Task2Stk[TASK2_STK_SIZE - 1], TASK2_PRIO) != OS_ERR_NONE ||
        OSTaskCreate(Task3, (void *)0, &Task3Stk[TASK3_STK_SIZE - 1], TASK3_PRIO) != OS_ERR_NONE)
    {
        printf("OSTaskCreate failed\n");
        return 1;
    }

    printf("uC/OS-II V%lu.%lu.%02lu booting ...\n",
           (unsigned long)OSVersion() / 10000u,
           (unsigned long)(OSVersion() % 10000u) / 100u,
           (unsigned long)OSVersion() % 100u);

    OSStart(); /* 启动多任务，永不返回 */

    return 0;
}
