/* m68k-elf-gcc 启动代码 —— 68000 模拟器
 * 初始化 SSP、清 BSS、跑 newlib 初始化、跳 main；main 返回后死循环。
 * 异常兜底：按向量号 + 现场 PC + 栈转储打印后停机（诊断用）。
 */
    .text
    .globl _start
_start:
    move.l  %sp, %d0            /* 保留栈指针（向量表已初始化） */
    lea     __bss_start, %a0
    lea     __bss_end, %a1
1:  cmpl    %a0, %a1
    beq.s   2f
    clr.b   (%a0)+
    bra.s   1b
2:  jsr     __libc_init_array   /* newlib 初始化（impure 区等） */
    peal    _fake_argv          /* argv = {"lua", NULL} */
    movel   #1, %sp@-           /* argc = 1（lua.c 的 createargtable 依赖 argc>=1） */
    jsr     main
    addql   #8, %sp
    /* main 返回后死循环 */
3:  bra.s   3b

    /* 异常兜底宏：tag=向量号；短帧 0(%sp)=SR 2(%sp)=PC */
.macro TRAPSTUB name, tag
    .globl \name
\name:
    moveq   #\tag, %d0
    bra.s   _trap_common
.endm

    TRAPSTUB _t_buserr, 2
    TRAPSTUB _t_addrerr, 3
    TRAPSTUB _t_illegal, 4
    TRAPSTUB _t_div0, 5
    TRAPSTUB _t_chk, 6
    TRAPSTUB _t_trapv, 7
    TRAPSTUB _t_priv, 8
    TRAPSTUB _t_linea, 10
    TRAPSTUB _t_linef, 11
    TRAPSTUB _t_trapn, 32

    /* 兼容旧符号 */
    .globl _trap_halt
    .globl _trap_buserr
_trap_halt:
_trap_buserr:
    moveq   #0, %d0

_trap_common:
    move.l  2(%sp), %d1         /* 异常返回 PC（短帧） */
    move.l  %d1, -(%sp)
    move.l  %d0, -(%sp)
    jsr     trap_report         /* trap_report(tag, pc)，不返回 */

    /* newlib 的 _init 由我们提供（弱符号，空实现即可） */
    .globl _init
    .type _init, @function
_init:
    rts

    .section .rodata
_fake_argv_name:
    .asciz "lua"
    .balign 4
_fake_argv:
    .long   _fake_argv_name
    .long   0
