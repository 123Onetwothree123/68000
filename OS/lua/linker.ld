/* m68k-elf-gcc 链接脚本 —— Lua（68000 模拟器，16MiB 纯 RAM + $F10001 UART）
 *
 * 内存布局：
 *   $00000000 向量表
 *     $00 = 初始 SSP（$00100000），$04 = 初始 PC（_start）
 *     $10/$28/$2C = 非法指令/Line-A/Line-F 等异常兜底（_trap_halt 死循环）
 *   $00000100 起 代码/只读数据
 *
 * Lua 不需要周期 IRQ，自动向量区保持为 0（不会触发）。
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
        LONG(_t_buserr)     /* $08 总线错误 */
        LONG(_t_addrerr)    /* $0C 地址错误 */
        LONG(_t_illegal)    /* $10 非法指令 */
        LONG(_t_div0)       /* $14 除零 */
        LONG(_t_chk)        /* $18 CHK */
        LONG(_t_trapv)      /* $1C TRAPV */
        LONG(_t_priv)       /* $20 特权违例 */
        LONG(_t_priv)       /* $24 Trace（不作区分） */
        LONG(_t_linea)      /* $28 Line-A */
        LONG(_t_linef)      /* $2C Line-F */
        . = 0x80;           /* TRAP #0-#15 全部兜底 */
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
        LONG(_t_trapn)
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
