# Tom Harte 单步测试台

对 CPU 核心做指令级正确性验证：逐条设置初始状态（寄存器 + RAM）→ 执行一条指令 → 比对最终状态。

## 获取测试数据（不进本仓库）

```sh
# sparse clone TomHarte/ProcessorTests 的 680x0/68000/v1（约 200MB .json.gz）
git clone --depth 1 --filter=blob:none --sparse https://github.com/TomHarte/ProcessorTests.git /tmp/harte68k
cd /tmp/harte68k && git sparse-checkout set 680x0/68000/v1
```

## 构建与运行

```sh
test/singlestep/build.sh                          # 产出 test/singlestep/singlestep
test/singlestep/run_all.sh [并发数] [指令名过滤]   # 全量/分组运行，输出每指令 pass/fail
test/singlestep/singlestep <文件.json.gz> [详细]   # 单文件运行
```

## 当前状态

1,000,060 / 1,000,060 全部通过（100%）。

上游 `ASL.b.json.gz` 有 2 条坏测试数据（期望终值的高 3 字节与初值不同，ASL.b 不可能改动高字节），
本地数据已按手算正确值修补（1583 号：d2=0xCDFB7FF8 sr=0x270A；1761 号：d2=0x417C7EF4）；
如重新下载数据，需对这两条做同样修补才能复现满分。

已知有意偏差：特权违规陷入（S=0 时的 MOVE to SR/STOP/RTE 等）与双重故障 halt 未建模，
v1 测试集无此类用例；transactions/prefetch 不比对（指令级模拟器）。
