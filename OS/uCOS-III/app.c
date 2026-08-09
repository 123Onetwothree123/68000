/* uC/OS-III 68000 模拟器演示应用
 *
 * 三个任务：
 *   Task1（优先级 4）：每 50 tick 打印一次
 *   Task2（优先级 5）：每 100 tick 打印一次
 *   Task3（优先级 6）：UART 回显任务，把终端输入逐行回显
 *
 * 系统节拍由模拟器周期 IRQ 驱动：
 *   IRQ_LEVEL=7 IRQ_INTERVAL=500000 build/68000 UCOS3_EMU.bin
 */
#include <os.h>
#include <app_cfg.h>
#include <stdarg.h>
#include <stdio.h>

/* 来自 uart.c（newlib syscall stub 同文件） */
int uart_poll(void);
int uart_getchar(void);

static OS_TCB Task1TCB;
static OS_TCB Task2TCB;
static OS_TCB Task3TCB;

static CPU_STK Task1Stk[APP_TASK1_STK_SIZE];
static CPU_STK Task2Stk[APP_TASK2_STK_SIZE];
static CPU_STK Task3Stk[APP_TASK3_STK_SIZE];

static OS_MUTEX PrintMutex; /* 互斥锁串行化 printf，避免输出交错 */

static void PrintfLocked(const char *fmt, ...)
{
    va_list ap;
    OS_ERR  err;

    OSMutexPend(&PrintMutex, 0, OS_OPT_PEND_BLOCKING, (CPU_TS *)0, &err);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    OSMutexPost(&PrintMutex, OS_OPT_POST_NONE, &err);
}

static void Task1(void *p_arg)
{
    OS_ERR err;

    (void)p_arg;
    for (;;) {
        PrintfLocked("Task1 (prio %d): tick=%lu ctx=%lu\n",
                     (int)APP_TASK1_PRIO,
                     (unsigned long)OSTimeGet(&err),
                     (unsigned long)OSTaskCtxSwCtr);
        OSTimeDly(50, OS_OPT_TIME_DLY, &err); /* 挂起 50 tick */
    }
}

static void Task2(void *p_arg)
{
    OS_ERR err;

    (void)p_arg;
    for (;;) {
        PrintfLocked("Task2 (prio %d): tick=%lu ctx=%lu\n",
                     (int)APP_TASK2_PRIO,
                     (unsigned long)OSTimeGet(&err),
                     (unsigned long)OSTaskCtxSwCtr);
        OSTimeDly(100, OS_OPT_TIME_DLY, &err); /* 挂起 100 tick */
    }
}

static void Task3(void *p_arg)
{
    OS_ERR err;
    char   buf[64];
    int    n = 0;

    (void)p_arg;
    for (;;) {
        if (uart_poll()) {
            char c = (char)uart_getchar();
            if (c == '\r' || c == '\n') {
                buf[n] = '\0';
                PrintfLocked("Task3 (prio %d) echo: \"%s\"\n", (int)APP_TASK3_PRIO, buf);
                n = 0;
            } else if (n < (int)sizeof(buf) - 1) {
                buf[n++] = c;
            }
        }
        OSTimeDly(1, OS_OPT_TIME_DLY, &err); /* 让出 CPU，等下一 tick 再查 UART */
    }
}

int main(void)
{
    OS_ERR     err;
    CPU_INT16U version;

    CPU_Init();  /* uC-CPU 初始化（本配置下基本为空操作） */
    OSInit(&err); /* uC/OS-III 初始化 */
    if (err != OS_ERR_NONE) {
        printf("OSInit failed: %d\n", (int)err);
        return 1;
    }

    OSMutexCreate(&PrintMutex, "PrintLock", &err);
    if (err != OS_ERR_NONE) {
        printf("OSMutexCreate failed: %d\n", (int)err);
        return 1;
    }

    OSTaskCreate(&Task1TCB, "Task1", Task1, (void *)0,
                 APP_TASK1_PRIO,
                 &Task1Stk[0], APP_TASK1_STK_SIZE / 10u, APP_TASK1_STK_SIZE,
                 0u, 0u, (void *)0,
                 OS_OPT_TASK_STK_CLR, &err);
    if (err != OS_ERR_NONE) {
        printf("OSTaskCreate(Task1) failed: %d\n", (int)err);
        return 1;
    }

    OSTaskCreate(&Task2TCB, "Task2", Task2, (void *)0,
                 APP_TASK2_PRIO,
                 &Task2Stk[0], APP_TASK2_STK_SIZE / 10u, APP_TASK2_STK_SIZE,
                 0u, 0u, (void *)0,
                 OS_OPT_TASK_STK_CLR, &err);
    if (err != OS_ERR_NONE) {
        printf("OSTaskCreate(Task2) failed: %d\n", (int)err);
        return 1;
    }

    OSTaskCreate(&Task3TCB, "Task3", Task3, (void *)0,
                 APP_TASK3_PRIO,
                 &Task3Stk[0], APP_TASK3_STK_SIZE / 10u, APP_TASK3_STK_SIZE,
                 0u, 0u, (void *)0,
                 OS_OPT_TASK_STK_CLR, &err);
    if (err != OS_ERR_NONE) {
        printf("OSTaskCreate(Task3) failed: %d\n", (int)err);
        return 1;
    }

    version = OSVersion(&err);
    printf("uC/OS-III V%u.%02u.%02u booting ...\n",
           (unsigned)(version / 10000u),
           (unsigned)((version % 10000u) / 100u),
           (unsigned)(version % 100u));

    OSStart(&err); /* 启动多任务，永不返回 */

    return 0;
}
