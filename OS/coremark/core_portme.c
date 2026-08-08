/* CoreMark 移植层实现 —— 68000 模拟器
 * 计时：模拟器指令计数器（0xF20000，8 字节大端，单位 = 已执行指令数），
 *       成绩即 "每百万指令的迭代数"（EE_TICKS_PER_SEC=1000000）。
 * 输出：ee_printf 走 newlib vprintf -> write -> UART（uart.c）。
 */
#include "coremark.h"
#include "core_portme.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

/* PERFORMANCE_RUN（TOTAL_DATA_SIZE=2000 默认）种子：0/0/0x66 -> known_id 0 */
#if VALIDATION_RUN
volatile ee_s32 seed1_volatile = 0x3415;
volatile ee_s32 seed2_volatile = 0x3415;
volatile ee_s32 seed3_volatile = 0x66;
#endif
#if PERFORMANCE_RUN
volatile ee_s32 seed1_volatile = 0x0;
volatile ee_s32 seed2_volatile = 0x0;
volatile ee_s32 seed3_volatile = 0x66;
#endif
#if PROFILE_RUN
volatile ee_s32 seed1_volatile = 0x8;
volatile ee_s32 seed2_volatile = 0x8;
volatile ee_s32 seed3_volatile = 0x8;
#endif
volatile ee_s32 seed4_volatile = ITERATIONS;
volatile ee_s32 seed5_volatile = 0;

/* --- 计时 --- */

/* 模拟器指令计数器：高 32 位在 0xF20000，低 32 位在 0xF20004（大端） */
#define INSN_COUNT_LO (*(volatile ee_u32 *)0xF20004)

CORETIMETYPE
barebones_clock(void)
{
    return INSN_COUNT_LO; /* 低 32 位足够（一次运行约千万条指令） */
}

#define GETMYTIME(_t)              (*_t = barebones_clock())
#define MYTIMEDIFF(fin, ini)       ((fin) - (ini))
#define TIMER_RES_DIVIDER          1
#define SAMPLE_TIME_IMPLEMENTATION 1
/* 1 "秒" = 100 万条指令：Iterations/Sec 读作"每百万指令迭代数"，
 * 这是与宿主速度无关的 CPU 效率指标。 */
#define EE_TICKS_PER_SEC           1000000

static CORETIMETYPE start_time_val, stop_time_val;

void
start_time(void)
{
    GETMYTIME(&start_time_val);
}
void
stop_time(void)
{
    GETMYTIME(&stop_time_val);
}
CORE_TICKS
get_time(void)
{
    return (CORE_TICKS)MYTIMEDIFF(stop_time_val, start_time_val);
}
secs_ret
time_in_secs(CORE_TICKS ticks)
{
    return ((secs_ret)ticks) / (secs_ret)EE_TICKS_PER_SEC;
}

ee_u32 default_num_contexts = 1;

/* --- 打印 / 内存 --- */

int
ee_printf(const char *fmt, ...)
{
    va_list args;
    int     ret;
    va_start(args, fmt);
    ret = vprintf(fmt, args);
    va_end(args);
    return ret;
}

void *
portable_malloc(ee_size_t size)
{
    return malloc(size);
}
void
portable_free(void *p)
{
    free(p);
}

void
portable_init(core_portable *p, int *argc, char *argv[])
{
    (void)argc;
    (void)argv;

    if (sizeof(ee_ptr_int) != sizeof(ee_u8 *))
    {
        ee_printf(
            "ERROR! Please define ee_ptr_int to a type that holds a "
            "pointer!\n");
    }
    if (sizeof(ee_u32) != 4)
    {
        ee_printf("ERROR! Please define ee_u32 to a 32b unsigned type!\n");
    }
    p->portable_id = 1;
}

void
portable_fini(core_portable *p)
{
    p->portable_id = 0;
}
