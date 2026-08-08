/* uart.c —— 68000 模拟器 UART 驱动 + newlib syscall
 *
 * $F10000 状态（bit7=发送就绪，bit0=接收有数据）
 * $F10001 数据（写=输出字符，读=取字符）
 *
 * 本移植不启用 RTEMS 的 termios/IMFS 控制台，printf 直接经由
 * newlib 的 _write_r -> write() 打到 UART。
 *
 * sbrk 从 RTEMS 内存描述（_Memory_Get）剩余区分配，与 RTEMS
 * 工作区共享同一块 RAM（工作区先消耗，C 堆紧随其后，不会重叠）。
 */
#include <errno.h>
#include <rtems/score/memory.h>
#include <rtems/bspIo.h>

#define UART_STATUS ( (volatile unsigned char *) 0xF10000 )
#define UART_DATA   ( (volatile unsigned char *) 0xF10001 )

void uart_putchar( char c )
{
  while ( ( *UART_STATUS & 0x80 ) == 0 ) {
  }
  *UART_DATA = (unsigned char) c;
}

int uart_getchar( void )
{
  while ( ( *UART_STATUS & 0x01 ) == 0 ) {
  }
  return *UART_DATA;
}

int uart_poll( void )
{
  return ( *UART_STATUS & 0x01 ) != 0;
}

/* --- RTEMS printk 输出钩子（libcsupport 的 rtems_putc/getchark 使用） --- */

static void bsp_uart_output_char( char c )
{
  uart_putchar( c );
}

static int bsp_uart_poll_char( void )
{
  return uart_poll() ? uart_getchar() : -1;
}

BSP_output_char_function_type BSP_output_char = bsp_uart_output_char;

BSP_polling_getchar_function_type BSP_poll_char = bsp_uart_poll_char;

/* --- newlib syscalls --- */

int write( int fd, const char *buf, int len )
{
  int i;

  (void) fd;
  for ( i = 0; i < len; ++i ) {
    uart_putchar( buf[i] );
  }
  return len;
}

int read( int fd, char *buf, int len )
{
  int i;

  (void) fd;
  for ( i = 0; i < len; ++i ) {
    if ( !uart_poll() ) {
      return i;
    }
    buf[i] = (char) uart_getchar();
  }
  return len;
}

int close( int fd )
{
  (void) fd;
  return -1;
}

int lseek( int fd, int offset, int whence )
{
  (void) fd;
  (void) offset;
  (void) whence;
  return -1;
}

int fstat( int fd, void *st )
{
  (void) fd;
  (void) st;
  return -1;
}

int isatty( int fd )
{
  (void) fd;
  return 1;
}

int kill( int pid, int sig )
{
  (void) pid;
  (void) sig;
  return -1;
}

int getpid( void )
{
  return 1;
}

void _exit( int code )
{
  (void) code;
  for ( ;; ) {
  }
}

void *sbrk( int incr )
{
  Memory_Area *area = _Memory_Get_area( _Memory_Get(), 0 );
  void *old = area->free;

  if ( incr < 0 || (char *) old + incr > (char *) area->end ) {
    errno = ENOMEM;
    return (void *) -1;
  }

  area->free = (char *) old + incr;
  return old;
}
