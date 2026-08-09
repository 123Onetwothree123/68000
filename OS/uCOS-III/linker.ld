/* m68k-elf-gcc 链接脚本 —— uC/OS-III（68000 模拟器，16MiB 纯 RAM + $F10001 UART）
 *
 * 内存布局：
 *   $00000000 向量表
 *     $00 = 初始 SSP（$00100000），$04 = 初始 PC（_start）
 *     $10/$2C/$28 = 非法指令/Line-F/Line-A 兜底
 *     $7C = 自动向量 31（IRQ_LEVEL=7 系统节拍 -> OSTickISR）
 *     $80 = TRAP #0（任务切换 -> OSCtxSw）
 *   $00000100 起 代码/只读数据
 *
 * 注意：系统节拍向量按 (24 + IRQ_LEVEL) * 4 定位，默认 IRQ_LEVEL=7 即 $7C；
 *       若用 IRQ_LEVEL=6 运行需把向量搬到 $78。
 */
OUTPUT_FORMAT("elf32-m68k")
OUTPUT_ARCH(m68k)
ENTRY(_start)

MEMORY
{
    RAM : ORIGIN = 0x00000000, LENGTH = 0x1000000
}

STACK_TOP = 0x00100000;

SECTIONS
{
    . = 0x00000000;
    .vectors : {
        LONG(STACK_TOP)     /* $00 复位：初始SSP */
        LONG(_start)        /* $04 复位：初始PC */
        . = 0x10;           /* $08/$0C/$10：总线错/地址错/非法指令兜底 */
        LONG(_trap_halt)
        LONG(_trap_halt)
        LONG(_trap_halt)
        . = 0x2C;           /* $28/$2C：Line-A/Line-F 兜底 */
        LONG(_trap_halt)
        LONG(_trap_halt)
        . = 0x7C;           /* 自动向量 31 = IRQ_LEVEL 7 系统节拍 */
        LONG(OSTickISR)
        . = 0x80;           /* TRAP #0 = uC/OS-III 任务切换 */
        LONG(OSCtxSw)
        . = 0x100;
    } > RAM

    .text : {
        *(.text*)          /* 代码 */
        *(.rodata*)        /* 只读数据 */
        __preinit_array_start = .;
        *(.preinit_array)
        __preinit_array_end = .;
        __init_array_start = .;
        *(.init_array*)
        __init_array_end = .;
    } > RAM

    .data : {
        *(.data*)          /* 已初始化数据 */
    } > RAM

    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        __bss_end = .;
        _end = .;           /* 堆起点（sbrk 用） */
    } > RAM

    /DISCARD/ : { *(.eh_frame*) }
}
