/* UART 驱动 + newlib syscall stub —— 68000 模拟器（与 link/m68k-elf-gcc 通用运行时相同）
 * $F10000 状态（bit7=发送就绪，bit0=接收有数据）
 * $F10001 数据（写=输出字符，读=取字符）
 * newlib 的 _write_r 等 reent 版本调用无下划线的 write/read/sbrk...，
 * 这里全部提供（m68k-elf-newlib 不带 libgloss syscalls）。
 */
#define UART_STATUS ((volatile unsigned char *)0xF10000)
#define UART_DATA   ((volatile unsigned char *)0xF10001)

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
    for (int i = 0; i < len; ++i)
    {
        if (!uart_poll())
        {
            return i;
        }
        buf[i] = (char)uart_getchar();
    }
    return len;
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

/* 简易堆：从链接器 _end 符号开始向上增长 */
extern char _end[];
static char *heap_ptr = _end;
void *sbrk(int incr)
{
    void *old = heap_ptr;
    heap_ptr += incr;
    return old;
}
