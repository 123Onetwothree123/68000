/* linker.ld —— RTEMS（68000 模拟器，16MiB 纯 RAM + $F10001 UART）
 *
 * 内存布局：
 *   $00000000 向量表
 *     $00 = 初始 SSP（$00100000），$04 = 初始 PC（_start）
 *     异常向量兜底 _trap_halt
 *     $7C = 自动向量 31（IRQ_LEVEL=7 周期 IRQ -> _rtems_tick_stub）
 *   $00000100 起 代码/只读数据/RTEMS linker set/数据
 *
 * RTEMS 6 的初始化依赖 linker set（.rtemsroset._Sysinit.* 等），
 * 必须 KEEP 并按名字排序（SORT 保证 .begin < .content.* < .end）。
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
        . = 0x08;           /* 异常向量兜底 */
        LONG(_trap_halt)    /* $08 总线错误 */
        LONG(_trap_halt)    /* $0C 地址错误 */
        LONG(_trap_halt)    /* $10 非法指令 */
        LONG(_trap_halt)    /* $14 除零 */
        LONG(_trap_halt)    /* $18 CHK */
        LONG(_trap_halt)    /* $1C TRAPV */
        LONG(_trap_halt)    /* $20 特权违例 */
        LONG(_trap_halt)    /* $24 Trace */
        LONG(_trap_halt)    /* $28 Line-A */
        LONG(_trap_halt)    /* $2C Line-F */
        . = 0x60;           /* $30-$5F 已用默认填充？此处补齐 */
        LONG(_trap_halt)    /* $60 伪中断 */
        . = 0x7C;           /* 自动向量 31 = IRQ_LEVEL 7 周期节拍 */
        LONG(_rtems_tick_stub)
        . = 0x100;
    } > RAM

    .text : {
        *(.text*)
        *(.rodata*)
        __preinit_array_start = .;
        KEEP (*(.preinit_array))
        __preinit_array_end = .;
        __init_array_start = .;
        KEEP (*(SORT(.init_array.*)))
        KEEP (*(.init_array*))
        __init_array_end = .;
    } > RAM

    /* RTEMS linker sets：系统初始化项、per-CPU 数据等 */
    .rtemsroset : {
        KEEP (*(SORT(.rtemsroset.*)))
    } > RAM

    .rtemsrwset : {
        KEEP (*(SORT(.rtemsrwset.*)))
    } > RAM

    .tdata : {
        _TLS_Data_begin = .;
        *(.tdata .tdata.* .gnu.linkonce.td.*)
        _TLS_Data_end = .;
    } > RAM

    .tbss : {
        _TLS_BSS_begin = .;
        *(.tbss .tbss.* .gnu.linkonce.tb.*)
        _TLS_BSS_end = .;
    } > RAM
    _TLS_Data_size = _TLS_Data_end - _TLS_Data_begin;
    _TLS_BSS_size = _TLS_BSS_end - _TLS_BSS_begin;
    _TLS_Size = _TLS_BSS_end - _TLS_Data_begin;
    _TLS_Alignment = MAX(ALIGNOF(.tdata), ALIGNOF(.tbss));

    .data : {
        *(.data*)
    } > RAM

    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        *(.rtemsstack.*)
        /* RTEMS 6 的对象控制块等在 .noinit.rtems.*（NOBITS），
           必须纳入 _end 之前，否则与堆区重叠（本移植踩过的坑） */
        *(.noinit*)
        __bss_end = .;
        . = ALIGN(8);
        _end = .;           /* RTEMS 内存区起点（工作区 + C 堆） */
    } > RAM

    /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.debug_gdb_scripts*) }
}
