/* init.c —— RTEMS hello world（68000 模拟器）
 *
 * Init 任务创建两个同优先级任务 Task-A / Task-B，两者各自循环
 * printf 并用 rtems_task_wake_after() 睡眠若干节拍，靠周期 IRQ
 * 驱动的 RTEMS 时钟节拍交替运行，随后 Init 删除自身。
 */
#include <rtems.h>
#include <rtems/config.h>
#include <stdio.h>

#define TASK_STACK_SIZE ( 8 * 1024 )

static rtems_task Printer( rtems_task_argument arg )
{
  const char *name = (const char *) arg;
  int i = 0;

  for ( ;; ) {
    printf( "[%s] hello %d (ticks since boot: %u)\n",
            name,
            i++,
            (unsigned) rtems_clock_get_ticks_since_boot() );
    rtems_task_wake_after( 20 );  /* 20 x 10ms = 200ms */
  }
}

static rtems_task Init( rtems_task_argument arg )
{
  rtems_id          id_a;
  rtems_id          id_b;
  rtems_status_code sc;

  (void) arg;

  printf( "\n*** RTEMS %s on 68000 simulator ***\n",
          rtems_get_version_string() );

  sc = rtems_task_create(
    rtems_build_name( 'T', 'A', ' ', ' ' ),
    2,
    TASK_STACK_SIZE,
    RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES,
    &id_a
  );
  if ( sc != RTEMS_SUCCESSFUL ) {
    printf( "Init: create Task-A failed: %d\n", (int) sc );
    rtems_task_delete( RTEMS_SELF );
  }

  sc = rtems_task_create(
    rtems_build_name( 'T', 'B', ' ', ' ' ),
    2,
    TASK_STACK_SIZE,
    RTEMS_DEFAULT_MODES,
    RTEMS_DEFAULT_ATTRIBUTES,
    &id_b
  );
  if ( sc != RTEMS_SUCCESSFUL ) {
    printf( "Init: create Task-B failed: %d\n", (int) sc );
    rtems_task_delete( RTEMS_SELF );
  }

  rtems_task_start( id_a, Printer, (rtems_task_argument) "Task-A" );
  rtems_task_start( id_b, Printer, (rtems_task_argument) "Task-B" );

  printf( "Init: tasks started, deleting myself\n" );
  rtems_task_delete( RTEMS_SELF );
}

/* --- RTEMS 配置（confdefs） --- */

#define CONFIGURE_APPLICATION_NEEDS_CLOCK_DRIVER
#define CONFIGURE_MICROSECONDS_PER_TICK 10000   /* 10ms 一节拍 */
#define CONFIGURE_TICKS_PER_TIMESLICE 50

#define CONFIGURE_MAXIMUM_TASKS 8

#define CONFIGURE_INIT_TASK_STACK_SIZE ( 8 * 1024 )
#define CONFIGURE_INIT_TASK_ARGUMENTS 0
#define CONFIGURE_INIT_TASK_INITIAL_MODES RTEMS_DEFAULT_MODES
#define CONFIGURE_RTEMS_INIT_TASKS_TABLE

#define CONFIGURE_APPLICATION_DISABLE_FILESYSTEM

#define CONFIGURE_INIT

#include <rtems/confdefs.h>
