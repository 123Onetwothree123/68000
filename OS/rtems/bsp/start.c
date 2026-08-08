/* start.c —— 68000 模拟器 RTEMS BSP 启动
 *
 * 提供上游 bsps/ 层通常负责的几块胶水：
 *  - _Memory_Get()            ：向 RTEMS 描述可用内存（_end ~ 16MiB）
 *  - RTEMS_SYSINIT_MEMORY 项  ：初始化内存描述
 *  - _Workspace_Handler_initialization()：单内存区工作区初始化
 *  - _Clock_Initialize()      ：时钟驱动——模拟器周期 IRQ（自动向量 31）
 *                               + 软件 timecounter（每节拍 +1）
 *  - _CPU_Counter_* 桩        ：m68k 端口只声明不实现，BSP 提供
 *  - _RTEMS_version           ：上游由 bsps/ 层定义的版本字符串
 *  - _CPU_Thread_Idle_body    ：默认 idle 任务体，上游由 BSP 提供
 *  - _TOD_mktime              ：上游由 RTEMS 补丁版 newlib 提供，这里精简实现
 *  - boot_card()              ：crt0 的 C 入口，启动 RTEMS 执行体
 */
#include <bsp.h>
#include <rtems/config.h>
#include <rtems/init.h>
#include <rtems/sysinit.h>
#include <rtems/rtems/intr.h>
#include <rtems/rtems/clock.h>
#include <rtems/timecounter.h>
#include <rtems/score/memory.h>
#include <rtems/score/wkspace.h>
#include <rtems/score/wkspaceinitone.h>
#include <rtems/score/cpu.h>
#include <rtems/bspIo.h>

extern char _end[];                      /* 链接脚本提供：已用 RAM 的末尾 */

void uart_putchar( char c );  /* bsp/uart.c */

#define RAM_END ( (void *) 0x01000000 )  /* 模拟器内存 16MiB */

static Memory_Area _bsp_memory_areas[1];

static Memory_Information _bsp_memory_information = {
  1,
  _bsp_memory_areas
};

const Memory_Information *_Memory_Get( void )
{
  return &_bsp_memory_information;
}

static void bsp_memory_initialize( void )
{
  _Memory_Initialize( &_bsp_memory_areas[0], _end, RAM_END );
}

RTEMS_SYSINIT_ITEM(
  bsp_memory_initialize,
  RTEMS_SYSINIT_MEMORY,
  RTEMS_SYSINIT_ORDER_MIDDLE
);

/* 单内存区的工作区初始化（上游 bsps/shared 等价物） */
void _Workspace_Handler_initialization( void )
{
  _Workspace_Initialize_for_one_area();
}

/* --- 时钟驱动：模拟器周期 IRQ -> RTEMS timecounter 节拍 --- */

static rtems_timecounter_simple _sim_tc;

static volatile uint32_t _sim_counter;

static uint32_t _sim_tc_get( rtems_timecounter_simple *tc )
{
  (void) tc;
  return _sim_counter;
}

static bool _sim_tc_is_pending( rtems_timecounter_simple *tc )
{
  (void) tc;
  return false;
}

static uint32_t _sim_tc_get_timecount( struct timecounter *tc )
{
  return rtems_timecounter_simple_upcounter_get(
    tc,
    _sim_tc_get,
    _sim_tc_is_pending
  );
}

static void _sim_tc_at_tick( rtems_timecounter_simple *tc )
{
  (void) tc;
  /* 无硬件挂起位需要清除：模拟器在服务后自动撤除 IRQ */
}

static void clock_isr( rtems_vector_number vector )
{
  (void) vector;
  ++_sim_counter;
  rtems_timecounter_simple_upcounter_tick(
    &_sim_tc,
    _sim_tc_get,
    _sim_tc_at_tick
  );
}

/*
 * confdefs（CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER）在
 * RTEMS_SYSINIT_DEVICE_DRIVERS 阶段调用本函数。
 * 向量表桩（0x7C -> _rtems_tick_stub）由链接脚本预置。
 */
void _Clock_Initialize( void )
{
  rtems_isr_entry old_handler;
  uint32_t        us_per_tick;

  us_per_tick = rtems_configuration_get_microseconds_per_tick();

  /* 虚拟硬件计数器：每节拍 +1，计数频率 = 每秒节拍数 */
  rtems_timecounter_simple_install(
    &_sim_tc,
    1000000 / us_per_tick,
    1,
    _sim_tc_get_timecount
  );

  (void) rtems_interrupt_catch( clock_isr, 31, &old_handler );
}

/* --- CPU counter 桩（无硬件计数器，节拍精度足够本演示） --- */

uint32_t _CPU_Counter_frequency( void )
{
  return 1000000;
}

CPU_Counter_ticks _CPU_Counter_read( void )
{
  return 0;
}

/* --- C 入口 --- */

/* 上游由 bsps/ 层定义的全局版本字符串（getversionstring.c 引用） */
const char _RTEMS_version[] = RTEMS_VERSION;

/* 默认 idle 任务体（score/threadidledefault.c 引用，上游由 BSP 提供） */
void *_CPU_Thread_Idle_body( uintptr_t ignored )
{
  (void) ignored;

  for ( ;; ) {
    /* idle 死循环，等待中断 */
  }
}



static void fatal_puts( const char *s )
{
  while ( *s != '\0' ) {
    uart_putchar( *s++ );
  }
}

static void fatal_hex( uint32_t v )
{
  int i;

  for ( i = 28; i >= 0; i -= 4 ) {
    uint32_t nibble = ( v >> i ) & 0xf;

    uart_putchar( (char) ( nibble < 10 ? '0' + nibble : 'a' + nibble - 10 ) );
  }
}

/* fatal 扩展（bsp.h 的 BSP_INITIAL_EXTENSION 引用） */
void bsp_fatal_extension(
  rtems_fatal_source source,
  bool               always_set_to_false,
  rtems_fatal_code   code
)
{
  (void) always_set_to_false;

  fatal_puts( "\n*** FATAL source=" );
  fatal_hex( (uint32_t) source );
  fatal_puts( " code=" );
  fatal_hex( (uint32_t) code );
  fatal_puts( " ***\n" );

  for ( ;; ) {
    /* 停机 */
  }
}

/*
 * _TOD_mktime：上游由 RTEMS 补丁版 newlib 提供（clocktodtoseconds.c 引用）。
 * 本移植提供精简实现：struct tm -> 自 1970-01-01 的秒数。
 */
time_t _TOD_mktime( struct tm *tim_p )
{
  static const uint16_t days_before_month[12] = {
    0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
  };
  int      year = tim_p->tm_year + 1900;
  int      mon = tim_p->tm_mon;        /* 0-11 */
  uint32_t days;
  int      y;

  days = (uint32_t) ( year - 1970 ) * 365;
  for ( y = 1970; y < year; ++y ) {
    if ( ( y % 4 == 0 && y % 100 != 0 ) || y % 400 == 0 ) {
      ++days;
    }
  }
  days += days_before_month[mon];
  if ( mon > 1 && ( ( year % 4 == 0 && year % 100 != 0 ) || year % 400 == 0 ) ) {
    ++days;
  }
  days += (uint32_t) tim_p->tm_mday - 1;

  return (time_t) days * 86400 + (uint32_t) tim_p->tm_hour * 3600 +
         (uint32_t) tim_p->tm_min * 60 + (uint32_t) tim_p->tm_sec;
}

void boot_card( void )
{
  rtems_initialize_executive();  /* 进入多任务，永不返回 */

  for ( ;; ) {
    /* 不可达 */
  }
}
