/* rosco_m68k machine.lib/basicio 适配层 —— 68000 模拟器
 *
 * 真实 rosco_m68k 上这些函数由 ROM 固件实现，底层走 MC68681 DUART
 * （r1.x 板子走 MC68901 MFP）。模拟器没有 DUART，这里把 machine.lib
 * 里程序实际用到的字符 I/O 函数替换为对模拟器内存映射 UART
 * （$F10000 状态 / $F10001 数据）的访问。函数名与 machine.h 一致，
 * basicio.h 的 print/readchar 等宏原样可用。
 *
 * 未实现的固件功能（EFP 向量、字符设备、中断控制等）没有程序用到，
 * 需要时再补。
 */
#include <stdint.h>
#include <stdbool.h>
#include <machine.h>

/* uart.c 里对模拟器 UART 的封装 */
extern void uart_putchar(char c);
extern int  uart_getchar(void);
extern int  uart_poll(void);

/*
 * machine.h 里的 _TIMER_100HZ 在真机上是固件 SDB 中的 100Hz 计数器
 * （链接脚本绝对符号）。模拟器没有固件，提供一个普通变量：
 * 只在 life 里被用作 srand 种子，恒为 0 也能跑。
 */
volatile uint32_t _TIMER_100HZ;

void mcPrint(char *str)
{
    while (*str)
    {
        uart_putchar(*str++);
    }
}

void mcPrintln(char *str)
{
    mcPrint(str);
    uart_putchar('\r');
    uart_putchar('\n');
}

void mcPrintchar(char c)
{
    uart_putchar(c);
}

void mcSendchar(char c)
{
    uart_putchar(c);
}

char mcReadchar(void)
{
    return (char)uart_getchar();
}

bool mcCheckchar(void)
{
    return uart_poll() != 0;
}

char mcInputchar(void)
{
    return (char)uart_getchar();
}

bool mcCheckInput(void)
{
    return uart_poll() != 0;
}

/* 与固件实现相同语义：忙等待，每 tick 约 18 个 CPU 周期 */
void mcBusywait(uint32_t ticks)
{
    while (ticks--)
    {
        __asm__ volatile ("nop");
    }
}

noreturn void mcHalt(void)
{
    __asm__ volatile ("stop #0x2700");
    __builtin_unreachable();
}
