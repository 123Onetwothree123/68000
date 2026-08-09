/*
*********************************************************************************************************
*                                               uC/CPU
*                                    CPU CONFIGURATION & PORT LAYER
*
* Filename : cpu.h
* Target   : Motorola 68000 / m68k-elf-gcc（68000 模拟器）
* Notes    : 基于 uC-CPU Template/cpu.h 填写；临界区用 GCC 内联汇编实现，
*            无需 cpu_a.asm。68000 的 SR 为 16 位，CPU_SR 只用低 16 位。
*********************************************************************************************************
*/

#ifndef  CPU_MODULE_PRESENT
#define  CPU_MODULE_PRESENT

#include  <cpu_def.h>
#include  <cpu_cfg.h>

#ifdef __cplusplus
extern  "C" {
#endif

/*
*********************************************************************************************************
*                                    CONFIGURE STANDARD DATA TYPES
*********************************************************************************************************
*/

typedef            void        CPU_VOID;
typedef            char        CPU_CHAR;                        /*  8-bit character                                     */
typedef  unsigned  char        CPU_BOOLEAN;                     /*  8-bit boolean or logical                            */
typedef  unsigned  char        CPU_INT08U;                      /*  8-bit unsigned integer                              */
typedef    signed  char        CPU_INT08S;                      /*  8-bit   signed integer                              */
typedef  unsigned  short       CPU_INT16U;                      /* 16-bit unsigned integer                              */
typedef    signed  short       CPU_INT16S;                      /* 16-bit   signed integer                              */
typedef  unsigned  int         CPU_INT32U;                      /* 32-bit unsigned integer（m68k 的 int/long 均 32 位） */
typedef    signed  int         CPU_INT32S;                      /* 32-bit   signed integer                              */
typedef  unsigned  long long   CPU_INT64U;                      /* 64-bit unsigned integer（m68k 的 long 只有 32 位）   */
typedef    signed  long long   CPU_INT64S;                      /* 64-bit   signed integer                              */

typedef            float       CPU_FP32;                        /* 32-bit floating point                                */
typedef            double      CPU_FP64;                        /* 64-bit floating point                                */


typedef  volatile  CPU_INT08U  CPU_REG08;                       /*  8-bit register                                      */
typedef  volatile  CPU_INT16U  CPU_REG16;                       /* 16-bit register                                      */
typedef  volatile  CPU_INT32U  CPU_REG32;                       /* 32-bit register                                      */
typedef  volatile  CPU_INT64U  CPU_REG64;                       /* 64-bit register                                      */


typedef            void      (*CPU_FNCT_VOID)(void);
typedef            void      (*CPU_FNCT_PTR )(void *p_obj);


/*
*********************************************************************************************************
*                                       CPU WORD CONFIGURATION
*********************************************************************************************************
*/

#define  CPU_CFG_ADDR_SIZE              CPU_WORD_SIZE_32        /* Defines CPU address word size  (in octets).          */
#define  CPU_CFG_DATA_SIZE              CPU_WORD_SIZE_32        /* Defines CPU data    word size  (in octets).          */
#define  CPU_CFG_DATA_SIZE_MAX          CPU_WORD_SIZE_32        /* Defines CPU maximum word size  (in octets).          */

#define  CPU_CFG_ENDIAN_TYPE            CPU_ENDIAN_TYPE_BIG     /* 68000 是大端                                          */


/*
*********************************************************************************************************
*                                 CONFIGURE CPU ADDRESS & DATA TYPES
*********************************************************************************************************
*/

typedef  CPU_INT32U  CPU_ADDR;
typedef  CPU_INT32U  CPU_DATA;

typedef  CPU_DATA    CPU_ALIGN;
typedef  CPU_ADDR    CPU_SIZE_T;


/*
*********************************************************************************************************
*                                       CPU STACK CONFIGURATION
*********************************************************************************************************
*/

#define  CPU_CFG_STK_GROWTH       CPU_STK_GROWTH_HI_TO_LO       /* 68000 栈向下增长                                      */

#define  CPU_CFG_STK_ALIGN_BYTES  (sizeof(CPU_ALIGN))

typedef  CPU_INT32U               CPU_STK;                      /* Defines CPU stack data type.                         */
typedef  CPU_ADDR                 CPU_STK_SIZE;                 /* Defines CPU stack size data type.                    */


/*
*********************************************************************************************************
*                                   CRITICAL SECTION CONFIGURATION
*
* 方法 STATUS_LOCAL：保存 SR 到局部变量后关中断（IPL=7），退出时恢复。
* 用 GCC 内联汇编实现，不改栈指针（与 uC/OS-II 移植用 ORI/ANDI 的理由相同：
* 避免与 GCC 的 SP 相对寻址冲突）。68000 只有 IPL 三位有效，ORI #0x0700 即关全部中断。
*********************************************************************************************************
*/

#define  CPU_CFG_CRITICAL_METHOD    CPU_CRITICAL_METHOD_STATUS_LOCAL

typedef  CPU_INT32U                 CPU_SR;                     /* 68000 SR 实际 16 位，仅用低 16 位                     */

#define  CPU_SR_ALLOC()             CPU_SR  cpu_sr = (CPU_SR)0


static __inline__  CPU_SR  CPU_SR_Save(void)                    /* Save    CPU status word & disable interrupts.        */
{
    CPU_SR  sr;
    __asm__ __volatile__("move.w  %%sr,%0\n\t"
                         "ori.w   #0x0700,%%sr"
                         : "=d"(sr)
                         :
                         : "memory");
    return (sr);
}

static __inline__  void  CPU_SR_Restore(CPU_SR cpu_sr)          /* Restore CPU status word.                             */
{
    __asm__ __volatile__("move.w  %0,%%sr"
                         :
                         : "d"(cpu_sr)
                         : "memory", "cc");
}


#define  CPU_INT_DIS()         do { cpu_sr = CPU_SR_Save(); } while (0)
#define  CPU_INT_EN()          do { CPU_SR_Restore(cpu_sr); } while (0)

#define  CPU_CRITICAL_ENTER()  do { CPU_INT_DIS(); } while (0)
#define  CPU_CRITICAL_EXIT()   do { CPU_INT_EN();  } while (0)


/*
*********************************************************************************************************
*                                    MEMORY BARRIERS CONFIGURATION
*********************************************************************************************************
*/

#define  CPU_MB()
#define  CPU_RMB()
#define  CPU_WMB()


/*
*********************************************************************************************************
*                                             MODULE END
*********************************************************************************************************
*/

#ifdef __cplusplus
}
#endif

#endif                                                          /* End of CPU module include.                           */
