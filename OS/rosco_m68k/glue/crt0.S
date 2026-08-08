/* m68k-elf-gcc 启动代码 —— rosco_m68k 软件 @ 68000 模拟器
 * 初始化 SSP、清 BSS、跑 newlib 初始化、跳 kmain（rosco 裸机程序入口约定）；
 * kmain 返回后死循环（真实硬件上会 warm reboot 回固件，这里直接停机）。
 */
    .text
    .globl _start
    .globl _trap_halt
_start:
    move.l  %sp, %d0            /* 保留栈指针（向量表已初始化） */
    lea     __bss_start, %a0
    lea     __bss_end, %a1
1:  cmpl    %a0, %a1
    beq.s   2f
    clr.b   (%a0)+
    bra.s   1b
2:  jsr     __libc_init_array   /* newlib 初始化（impure 区等） */
    jsr     kmain               /* rosco 程序入口是 kmain 而不是 main */
    /* kmain 返回后死循环，TRAP#0 兜底向量也停在这里 */
_trap_halt:
    bra.s   _trap_halt

    /* newlib 的 _init 由我们提供（弱符号，空实现即可） */
    .globl _init
    .type _init, @function
_init:
    rts
