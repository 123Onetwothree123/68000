/*
 * cpuopts.h —— RTEMS waf 构建系统生成的配置头的手工替代品。
 *
 * 上游 RTEMS 6 由 waf configure 根据选项生成此文件（RTEMS_SMP /
 * RTEMS_MULTIPROCESSING / RTEMS_POSIX_API / RTEMS_DEBUG ...）。
 * 本移植使用最小单处理器配置，所有特性宏均不定义（即默认关闭），
 * 因此本文件只需要存在并带头文件保护即可。
 */
#ifndef _RTEMS_SCORE_CPUOPTS_H
#define _RTEMS_SCORE_CPUOPTS_H

/* 最小配置：单处理器、无 POSIX API、无多处理、无 SMP、非调试构建 */

/* 版本宏（上游由 waf 依据仓库版本生成；sparse clone 无版本文件，取 6.1） */
#define RTEMS_VERSION "6.1"
#define __RTEMS_MAJOR__ 6
#define __RTEMS_MINOR__ 1
#define __RTEMS_REVISION__ 0

#endif /* _RTEMS_SCORE_CPUOPTS_H */
