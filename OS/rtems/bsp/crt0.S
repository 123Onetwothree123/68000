/* crt0.S —— 68000 模拟器 RTEMS 启动代码
 *
 * 复位后 SSP/PC 已由向量表（linker.ld 的 .vectors 段）装入；
 * 复位 SR=0x2700（特权态、IPL=7，中断全屏蔽），符合 RTEMS 对
 * "进入初始化时中断关闭" 的要求。清 BSS 后进入 boot_card()，
 * 永不返回。
 */
    .text
    .globl _start
_start:
    lea     __bss_start, %a0
    lea     __bss_end, %a1
1:  cmp.l   %a0, %a1
    beq.s   2f
    clr.b   (%a0)+
    bra.s   1b
2:  jsr     boot_card          /* rtems_initialize_executive()，不返回 */
3:  bra.s   3b                 /* 兜底死循环 */

/*
 * 周期 IRQ 入口桩（IRQ_LEVEL=7 -> 自动向量 31 -> 向量偏移 0x7C）。
 *
 * m68000 没有 VBR（M68K_HAS_VBR=0），cpu_asm.S 的 _ISR_Handler 期望
 * 栈顶有一个 "格式/向量偏移" 字（FVO），由 BSP 的中断桩压入——
 * 与 score/cpu/m68k/cpu.c 中 _CPU_ISR_jump_table 生成的指令序列一致：
 *   move.w #(vector<<2), -(sp) ; jmp _ISR_Handler
 */
    .align  4
    .globl  _rtems_tick_stub
_rtems_tick_stub:
    move.w  #(31*4), %sp@-
    jmp     _ISR_Handler

    .globl _trap_halt
_trap_halt:
    bra.s   _trap_halt
