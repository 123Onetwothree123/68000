/* m68k-elf-gcc 启动代码 —— 68000 模拟器（CoreMark）
 * 初始化 SSP、清 BSS、跑 newlib 初始化、跳 main；main 返回后死循环。
 * 另含系统节拍 ISR：仅递增 tick_count 后 RTE（硬件定时器中断自动撤除）。
 */
    .text
    .globl _start
    .globl _trap_halt
_start:
    andi    #0xF8FF, %sr        /* IPL 7 -> 0，放开周期 IRQ（复位后 SR=0x2700） */
    lea     __bss_start, %a0
    lea     __bss_end, %a1
1:  cmpl    %a0, %a1
    beq.s   2f
    clr.b   (%a0)+
    bra.s   1b
2:  jsr     __libc_init_array   /* newlib 初始化（impure 区等） */
    jsr     main
    /* main 返回后死循环，兜底向量也停在这里 */
_trap_halt:
    bra.s   _trap_halt

    /* 周期 IRQ（IRQ_LEVEL=7 -> 自动向量 $7C）：tick_count++ */
    .globl tick_isr
tick_isr:
    addq.l  #1, tick_count
    rte

    /* newlib 的 _init 由我们提供（弱符号，空实现即可） */
    .globl _init
    .type _init, @function
_init:
    rts
