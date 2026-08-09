/*
*********************************************************************************************************
*                                               uC/CPU
*                                    CPU CONFIGURATION & PORT LAYER
*
* Filename : cpu_cfg.h
* Target   : Motorola 68000 / m68k-elf-gcc（68000 模拟器）
* Notes    : 基于 uC-CPU Cfg/Template/cpu_cfg.h；全部特性从简（关名字/时间戳/缓存），
*            CPU_CntLeadZeros 用 cpu_core.c 的 C 实现。
*********************************************************************************************************
*/

#ifndef  CPU_CFG_MODULE_PRESENT
#define  CPU_CFG_MODULE_PRESENT

/* 注意：不要在此 #include <lib_def.h> —— lib_def.h 依赖 cpu.h 里定义的
 * CPU_CFG_DATA_SIZE*，必须在 cpu.h 之后包含；DEF_DISABLED 等宏是延迟展开的，
 * 在使用处（cpu_core.h 已包含 lib_def.h 之后）解析。 */

/*
*********************************************************************************************************
*                                       CPU NAME CONFIGURATION
*********************************************************************************************************
*/
                                                                /* Configure CPU host name feature :                    */
#define  CPU_CFG_NAME_EN                        DEF_DISABLED
                                                                /* Configure CPU host name ASCII string size :          */
#define  CPU_CFG_NAME_SIZE                                16


/*
*********************************************************************************************************
*                                     CPU TIMESTAMP CONFIGURATION
*********************************************************************************************************
*/
                                                                /* Configure CPU timestamp features :                   */
#define  CPU_CFG_TS_32_EN                       DEF_DISABLED
#define  CPU_CFG_TS_64_EN                       DEF_DISABLED
                                                                /* Configure CPU timestamp timer word size :            */
#define  CPU_CFG_TS_TMR_SIZE                    CPU_WORD_SIZE_32


/*
*********************************************************************************************************
*                        CPU INTERRUPTS DISABLED TIME MEASUREMENT CONFIGURATION
*********************************************************************************************************
*/

#if 0                                                           /* Configure CPU interrupts disabled time measurements  */
#define  CPU_CFG_INT_DIS_MEAS_EN
#endif

                                                                /* Configure number of interrupts disabled overhead :   */
#define  CPU_CFG_INT_DIS_MEAS_OVRHD_NBR                    1u


/*
*********************************************************************************************************
*                                    CPU COUNT ZEROS CONFIGURATION
*
* 不定义 *_ASM_PRESENT：CPU_CntLeadZeros()/CPU_CntTrailZeros() 用 cpu_core.c 的 C 实现。
*********************************************************************************************************
*/


/*
*********************************************************************************************************
*                                          CACHE MANAGEMENT
*********************************************************************************************************
*/

#define  CPU_CFG_CACHE_MGMT_EN            DEF_DISABLED


/*
*********************************************************************************************************
*                                             MODULE END
*********************************************************************************************************
*/

#endif                                                          /* End of CPU cfg module include.                       */
