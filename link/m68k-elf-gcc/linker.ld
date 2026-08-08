/* m68k-elf-gcc 链接脚本 —— 68000 模拟器（16MiB 纯 RAM + $F10001 UART）
 *
 * 内存布局：
 *   $00000000 向量表（$0 = 初始SSP，$4 = 初始PC，$80 = TRAP#0）
 *   $00000100 起 代码/只读数据
 *   $00100000 栈顶（向下增长）
 *
 * 用法（m68k-elf-gcc 16.1.0，AUR: m68k-elf-binutils / m68k-elf-gcc / m68k-elf-newlib）：
 *   m68k-elf-gcc -m68000 -Os -ffreestanding -c crt0.S -o crt0.o
 *   m68k-elf-gcc -m68000 -Os -ffreestanding -c uart.c -o uart.o
 *   m68k-elf-gcc -m68000 -Os -ffreestanding -c hello.c -o hello.o
 *   m68k-elf-gcc -m68000 -nostartfiles -T linker.ld crt0.o uart.o hello.o -lc -o hello.elf
 *   m68k-elf-objcopy -O binary hello.elf HELLO_EMU.bin
 *   ./build/68000 HELLO_EMU.bin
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
        . = 0x80;           /* 跳过异常向量区到 TRAP#0 */
        LONG(_trap_halt)    /* $80 TRAP#0 向量：死循环兜底 */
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
