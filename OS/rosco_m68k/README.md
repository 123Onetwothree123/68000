# rosco_m68k 软件（68000 模拟器移植）

[rosco_m68k](https://github.com/rosco-m68k/rosco_m68k) 是 Ross Bamford 的
Motorola 68000 自制单板机项目。本目录把它的用户态示例软件移植到模拟器上运行：
借用上游示例源码，用自己的 crt0 + 链接脚本 + 适配层替换掉对 ROM 固件
（MC68681 DUART）的依赖。

## 内容

```
code/             上游源码（sparse checkout，只保留需要的子目录）
  software/         示例程序（life、adventure、dhrystone 等，对应上游 code/software）
  starter_projects/ 官方模板工程（hello-world 的 kmain.c 来源）
glue/             模拟器适配层
  crt0.S            启动代码：清 BSS → newlib 初始化 → kmain（rosco 入口约定）
  uart.c            模拟器 UART 驱动 + newlib syscall stub（同通用运行时）
  rosco_glue.c      machine.lib/basicio 函数在模拟器 UART 上的实现
  linker.ld         链接脚本（布局与 link/m68k-elf-gcc 通用运行时一致）
hello-world/      Hello, world（kmain.c 借用上游 starter_c 模板）
Makefile          构建（m68k-elf-gcc），产出 HELLO_EMU.bin / LIFE_EMU.bin
```

已移植程序：

| 镜像 | 程序 | 说明 |
|------|------|------|
| `HELLO_EMU.bin` | hello-world | 上游已无 `code/software/hello-world` 目录（查过全部分支/标签的提交历史），采用官方 `code/starter_projects/starter_c/kmain.c` 模板（printf 打印 `Hello, world! 😃`） |
| `LIFE_EMU.bin` | life | Conway 生命游戏（上游 `code/software/life`，ANSI 终端绘制，用到 `print`/`checkchar`/`readchar`/`_TIMER_100HZ`） |

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
make            # 产出 HELLO_EMU.bin 和 LIFE_EMU.bin
```

## 运行

```sh
# SDB 调试器（默认启用）会先接管终端，stdin 喂 c 回车继续运行
printf 'c\n' | build/68000 OS/rosco_m68k/HELLO_EMU.bin
printf 'c\n' | timeout 20 build/68000 OS/rosco_m68k/LIFE_EMU.bin
```

- hello-world：打印 `Hello, world! 😃` 后停机（kmain 返回，真机上会 warm reboot 回固件，模拟器里死循环）
- life：VT100 清屏后持续渲染生命游戏（反白色块 = 活细胞），底行显示
  Gen/Max/Games/Static/Toggle/Extinct 统计；运行中按任意键退出单局，`r` 重开。
  自动验证时可看到世代替换、种群灭绝/静止/振荡统计递增，说明演化逻辑正常

## 移植要点

- **DUART 替换**：rosco 程序的字符 I/O 走 ROM 固件（r2.x 板子是 0xF00001 的
  MC68681 DUART，经固件 EFP 向量间接调用）。模拟器没有 DUART，做法是软件侧适配：
  `glue/rosco_glue.c` 提供 `machine.h` 声明的 `mcPrint`/`mcPrintln`/`mcPrintchar`/
  `mcSendchar`/`mcReadchar`/`mcCheckchar` 等函数，直接读写模拟器内存映射 UART
  （`$F10000` 状态 / `$F10001` 数据）。上游 `basicio.h` 的 `print`/`readchar` 等
  宏就是这些函数的别名，示例源码零改动。
- **printf**：示例里的 `printf` 走 newlib（m68k-elf-newlib），`glue/uart.c` 提供
  `write`/`read`/`sbrk` 等 syscall stub 落到同一个 UART（与 uC/OS-II 移植相同套路）。
- **入口约定**：rosco 裸机程序入口是 `kmain()` 而非 `main()`，固件加载二进制后
  调它。`glue/crt0.S` 在 newlib 初始化后 `jsr kmain`；life 自带的 `kmain.c`
  再转发到自己的 `main(0, NULL)`。
- **`_TIMER_100HZ`**：真机上是固件 SDB 里的 100Hz 计数器（链接脚本绝对符号），
  life 用它做 `srand` 种子。glue 里定义为普通变量（恒 0），不影响运行，
  只是每局初始种群固定。
- **链接布局**：镜像从 0 地址加载，向量表（初始 SSP/PC）由 `glue/linker.ld`
  生成，与通用运行时一致；不需要周期 IRQ。
- 上游源码入库方式：`git clone --depth 1 --filter=blob:none --sparse` +
  `sparse-checkout code/software code/starter_projects`，删除 `.git`。
  上游文件未做任何修改，所有适配都在 `glue/`。
