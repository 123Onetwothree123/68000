/* m68k-elf-gcc 启动代码 —— 68000 模拟器（CoreMark）
 * 初始化 SSP、清 BSS、跑 newlib 初始化、跳 main；main 返回后死循环。
 * 计时用模拟器指令计数器（0xF20000），无需节拍 ISR。
 */
    .text
    .globl _start
    .globl _trap_halt
_start:
    andi    #0xF8FF, %sr        /* IPL 7 -> 0（复位后 SR=0x2700；裸机无需屏蔽中断） */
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

    /* newlib 的 _init 由我们提供（弱符号，空实现即可） */
    .globl _init
    .type _init, @function
_init:
    rts
