/* bsp.h —— 68000 模拟器 BSP 设置（confdefs 通过 <bsp.h> 读取 BSP_* 宏） */
#ifndef BSP_H
#define BSP_H

#include <rtems.h>

#ifdef __cplusplus
extern "C" {
#endif

/* fatal 扩展：打印 fatal 信息后停机（UART 输出后死循环） */
void bsp_fatal_extension(
  rtems_fatal_source source,
  bool               always_set_to_false,
  rtems_fatal_code   code
);

/*
 * 上游 libbsp 总会提供一个 BSP_INITIAL_EXTENSION（否则 confdefs 不生成
 * _User_extensions_Initial_extensions 而 userext.c 无条件引用它）。
 */
#define BSP_INITIAL_EXTENSION { .fatal = bsp_fatal_extension }

#ifdef __cplusplus
}
#endif

#endif /* BSP_H */
