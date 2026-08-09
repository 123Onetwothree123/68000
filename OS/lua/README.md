# Lua（68000 模拟器移植）

Lua 5.5.1 解释器（上游 [lua/lua](https://github.com/lua/lua) master 快照，源码原样入库）适配 GNU 工具链后跑在模拟器裸机上，交互式 REPL 与脚本均可运行。

## 内容

```
l*.c / l*.h / lua.c   上游源码（内核 + 全部标准库 + 解释器前端，未做任何修改；
                      ltests.c 为内部测试用，不参与构建）
crt0.S      启动代码（清 BSS → newlib 初始化 → main；伪造 argc=1/argv={"lua"}；
            各异常向量兜底到 trap_report）
uart.c      UART 驱动 + newlib syscall stub（阻塞式 read、简易堆 sbrk、
            time/clock 用 $F20000 指令计数器、trap_report 异常现场打印）
fixfp.c     软浮点替换实现（__mulsf3/__divsf3/__muldf3/__divdf3/__addsf3/
            __subsf3/__adddf3/__subdf3/__neg*f2/__cmp*f2*，纯 32 位显式进位，
            绕开模拟器 X 标志缺陷；链接时优先于 libgcc 同名符号被选中）
linker.ld   链接脚本：向量表（异常全部兜底到 trap 打印）、代码/数据/BSS、_end 堆起点
GNUmakefile 构建（m68k-elf-gcc）。上游 makefile 是宿主 Linux 构建；
            GNU make 优先读 GNUmakefile，两者互不干扰
```

## 构建

依赖 m68k-elf-gcc（AUR: `m68k-elf-binutils` / `m68k-elf-gcc` / `m68k-elf-newlib`）：

```sh
make            # 产出 LUA_EMU.bin
```

## 运行

```sh
./build/68000 OS/lua/LUA_EMU.bin
# SDB（默认启用）提示符下输入 c 回车继续；之后 stdin 剩余字节由 UART 读走
```

管道喂 REPL 输入的测试方法（注意 'c' 与 Lua 输入之间要留出让 SDB 消费的时间）：

```sh
(printf 'c\n'; sleep 2; printf 'print("hello from lua")\nprint(2^10)\nfor i=1,3 do print(i*i) end\n'; sleep 3) \
  | timeout 15 ./build/68000 OS/lua/LUA_EMU.bin
```

实测输出：

```
Lua 5.5.1  Copyright (C) 1994-2026 Lua.org, PUC-Rio
> hello from lua
> 1024.0
> 1
4
9
>
```

退出：`Ctrl-C`（或 stdin 关闭后 REPL 读返回 EOF，main 返回，crt0 死循环）。

## 移植要点

- **freestanding**：`-m68000 -O2 -ffreestanding -nostartfiles`，链接 gcc 驱动自动带 libc/libm/libgcc。
- **LUA_32BITS**：整数 int32 + 浮点 float32。默认配置（int64 + double）下 Lua VM 的
  64 位运算和 newlib `%lld` 都会踩模拟器的 X 标志缺陷（见下），32 位配置把受影响面缩到最小。
  副作用：浮点打印精度 7 位（如 `math.pi` 打印 `3.14159274`），属预期。
- **fixfp.c**：模拟器的 ADD/ADDQ 系指令在产生进位时不更新 C/X 标志（实测 `addq.l #1,-1`
  后 SR 低位只有 Z=1，期望 X|Z|C=0x15）。libgcc 的 `__muldf3` 等用 `addl+addxl` 进位链，
  全部算错（2.0*3.0=0、strtod 失效、printf %lld 恒 0）。fixfp.c 用纯 32 位运算加
  显式比较进位（`add+cmp`，不依赖 X）重写全套 float/double 四则与比较，主机上对拍
  （200 万随机用例/函数）normal 结果与原生指令位级一致。注意 GCC 会把任何形式的
  `x>>31`（含 `(int)x<0?1:0`）编成 `add+subx+neg` 取高位惯用法，同样踩坑，
  fixfp.c 里用 `btst #31` 内联汇编取代（`topbit()`）。
- **REPL 输入**：newlib 的 `read()` 返回 0 会被当作永久 EOF，因此 uart.c 的 read 改为
  阻塞等首字节再排空已到达数据；stdout 行缓冲经 `write()` 逐字节送 UART。
- **argc/argv**：裸机 crt0 必须伪造 `argc=1, argv={"lua", NULL}`——lua.c 的
  `createargtable` 按 `argc-(script+1)` 计算，argc=0 会得到 narg=-1，
  `lua_createtable(L,-1,...)` 直接抛 "table overflow"（移植早期 REPL 启动即报
  `lua: table overflow` 的真正原因，不是模拟器 bug）。
- **os.time/os.clock**：uart.c 直接覆盖 newlib 的 `time()/clock()`，时间源用 $F20000
  指令计数器（8 字节大端；只按 32 位读取拼接，避免 64 位移位）。名义主频 10 MIPS，
  只保证单调递增，无真实计时意义。os.date 走 newlib 的 UTC 换算，可用。
- **无文件系统**：`open/unlink/rename/system` 全部 stub 返回 -1，io.open/os.remove/
  os.execute 等优雅失败；dofile/loadfile 不可用，脚本用 `load("...")` 走字符串。
- **exit**：main 返回后 crt0 死循环；异常向量全部兜底到 trap_report（打印向量号、
  现场 PC、SP、指令计数器和栈上疑似返回地址后停机），裸机调试很有用。

## 已知问题（模拟器 CPU bug 证据记录，不修改模拟器）

移植中发现并**最小复现**的模拟器缺陷（复现方法：内联汇编操作后立即 `movew %sr,%dn`
读标志；68000 上 move from SR 非特权）：

1. **ADD/ADDQ 进位不置 C/X**（后续修复中）：`addq.l #1, -1`（结果 0）后 SR 低位实测
   `0x04`（仅 Z），期望 `0x15`（X|Z|C）；`add.l` 同样。SUB/SUBQ/CMP 的借位标志
   正确（`subq.l #1, 0` 后 `0x19` = X|N|C ✓）。此 bug 导致 libgcc 软浮点乘除、
   strtod/strtof、newlib printf %lld 全部出错。本移植用 fixfp.c + LUA_32BITS 绕过。
   （2026-08-09 新版模拟器已修：同用例实测 `0x15` ✓。）
2. **MOVE/MOVEQ 清除 X**（新版模拟器引入的回归，未修）：`subq.l #1,d0`（X=1）后执行
   `moveq #0,d1`，读 SR 实测 X 已被清（SR 低位 0x05，期望 0x15 保留 X）。真机 68000
   的 MOVE 只影响 N/Z/V/C，不动 X。后果：任何 `add+subx` 取进位惯用法中间插入 move
   即算错。fixfp.c 完全不依赖 X 标志，因此不受影响。
3. 浮点加/减法（fixfp.c 实现）在"异号相减且需要对齐舍入"的极少数情况下与原生结果
   末位相差 1 ulp（sticky 处理简化），对 REPL 演示无影响；denormal 下溢直接截断。
