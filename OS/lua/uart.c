/* UART 驱动 + newlib syscall stub —— 68000 模拟器
 * $F10000 状态（bit7=发送就绪，bit0=接收有数据）
 * $F10001 数据（写=输出字符，读=取字符）
 * $F20000 指令计数器（8 字节大端，已执行指令数）——给 os.time/os.clock 当时间源
 * newlib 的 _write_r 等 reent 版本调用无下划线的 write/read/sbrk...，
 * 这里全部提供（m68k-elf-newlib 不带 libgloss syscalls）。
 */
#include <time.h>

#define UART_STATUS ((volatile unsigned char *)0xF10000)
#define UART_DATA   ((volatile unsigned char *)0xF10001)
#define INSN_COUNT  ((volatile unsigned char *)0xF20000)

void uart_putchar(char c)
{
    while ((*UART_STATUS & 0x80) == 0)
    {
    }
    *UART_DATA = (unsigned char)c;
}
int uart_getchar(void)
{
    while ((*UART_STATUS & 0x01) == 0)
    {
    }
    return *UART_DATA;
}
int uart_poll(void)
{
    return (*UART_STATUS & 0x01) != 0;
}

/* 异常兜底报告：crt0 传入向量号与异常返回 PC，打印寄存器/栈后停机 */
void trap_report(unsigned long tag, unsigned long pc)
{
    static const char hex[] = "0123456789abcdef";
    unsigned long *sp;
    __asm__ volatile("move.l %%sp,%0" : "=r"(sp));
    const char *p = "\r\nTRAP vec=";
    while (*p)
    {
        uart_putchar(*p++);
    }
    uart_putchar(hex[(tag >> 4) & 0xF]);
    uart_putchar(hex[tag & 0xF]);
    p = " PC=";
    while (*p)
    {
        uart_putchar(*p++);
    }
    for (int i = 7; i >= 0; --i)
    {
        uart_putchar(hex[(pc >> (i * 4)) & 0xF]);
    }
    p = " SP=";
    while (*p)
    {
        uart_putchar(*p++);
    }
    for (int i = 7; i >= 0; --i)
    {
        uart_putchar(hex[(((unsigned long)sp) >> (i * 4)) & 0xF]);
    }
    /* 已执行指令数（0xF20000 设备，8 字节大端；只取低 32 位） */
    {
        unsigned long lo = 0;
        for (int i = 4; i < 8; ++i)
        {
            lo = (lo << 8) | INSN_COUNT[i];
        }
        p = " IC=";
        while (*p)
        {
            uart_putchar(*p++);
        }
        for (int i = 7; i >= 0; --i)
        {
            uart_putchar(hex[(lo >> (i * 4)) & 0xF]);
        }
    }
    uart_putchar('\r');
    uart_putchar('\n');
    /* 栈转储：疑似代码地址（落在镜像范围内）的打成 [addr] 方便人工回溯 */
    for (int i = 0; i < 48; ++i)
    {
        unsigned long v = sp[i];
        if (v >= 0x100 && v < 0x60000)
        {
            uart_putchar('[');
            for (int j = 7; j >= 0; --j)
            {
                uart_putchar(hex[(v >> (j * 4)) & 0xF]);
            }
            uart_putchar(']');
            uart_putchar(' ');
        }
    }
    uart_putchar('\r');
    uart_putchar('\n');
    for (;;)
    {
    }
}

/* --- newlib syscalls --- */
int write(int fd, const char *buf, int len)
{
    (void)fd;
    for (int i = 0; i < len; ++i)
    {
        uart_putchar(buf[i]);
    }
    return len;
}
int read(int fd, char *buf, int len)
{
    (void)fd;
    /* 第一个字节阻塞等待（返回 0 会被 newlib 当作永久 EOF，REPL 就废了），
     * 之后把已到数据取完为止 */
    int i = 0;
    if (len > 0)
    {
        buf[0] = (char)uart_getchar();
        i = 1;
        while (i < len && uart_poll())
        {
            buf[i] = (char)uart_getchar();
            ++i;
        }
    }
    return i;
}
int open(const char *path, int flags, ...)
{
    (void)path;
    (void)flags;
    return -1;              /* 无文件系统，fopen 一律失败 */
}
int close(int fd)
{
    (void)fd;
    return -1;
}
int lseek(int fd, int offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return -1;
}
int fstat(int fd, void *st)
{
    (void)fd;
    (void)st;
    return -1;
}
int isatty(int fd)
{
    (void)fd;
    return 1;
}
int kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    return -1;
}
int getpid(void)
{
    return 1;
}
void _exit(int code)
{
    (void)code;
    for (;;)
    {
    }
}

/* 无文件系统：loslib 的 os.remove/os.rename/os.execute 全部失败返回 */
int unlink(const char *path)
{
    (void)path;
    return -1;
}
int rename(const char *oldp, const char *newp)
{
    (void)oldp;
    (void)newp;
    return -1;
}
int system(const char *cmd)
{
    (void)cmd;
    return -1;
}

/* --- 时间：用指令计数器喂 time()/clock()（loslib 的 os.time/os.clock） ---
 * 直接覆盖 newlib 的 time/clock，免得依赖 _gettimeofday/_times 等内部桩。
 * 名义主频取 10 MIPS（只是让返回值随运行递增，无真实计时意义）。
 * 注意：全程只用 32 位运算——64 位移位会被 GCC 编成 addx/subx 进位链，
 * 而模拟器的 X 标志不更新，64 位运算会算错。
 */
#define INSN_PER_SEC 10000000UL

static void read_insn_count(unsigned long *hi, unsigned long *lo)
{
    unsigned long h = 0, l = 0;
    for (int i = 0; i < 4; ++i)
    {
        h = (h << 8) | INSN_COUNT[i];
    }
    for (int i = 4; i < 8; ++i)
    {
        l = (l << 8) | INSN_COUNT[i];
    }
    *hi = h;
    *lo = l;
}

time_t time(time_t *t)
{
    unsigned long hi, lo;
    read_insn_count(&hi, &lo);
    /* 秒 ≈ 总指令数 / 10M；2^32 / 10M ≈ 429 */
    time_t now = (time_t)(hi * 429UL + lo / INSN_PER_SEC);
    if (t)
    {
        *t = now;
    }
    return now;
}

clock_t clock(void)
{
    unsigned long hi, lo;
    read_insn_count(&hi, &lo);
    /* ticks = 总数 / 10（CLOCKS_PER_SEC=1e6，10M/s -> /10） */
    return (clock_t)(hi * 429496729UL + hi * 6UL / 10UL + lo / 10UL);
}

/* 简易堆：从链接器 _end 符号开始向上增长 */
extern char _end[];
static char *heap_ptr = _end;
void *sbrk(int incr)
{
    void *old = heap_ptr;
    heap_ptr += incr;
    return old;
}
