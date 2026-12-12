# PolyBench 实验

## 重放已归档的 trace

在 x86-64 Ubuntu 或 WSL2 Ubuntu 的仓库根目录运行。重放需要 Bash、Make、C11 编译器和 Python 3.8+ 标准库。脚本逐份解压并校验 SHA-256 与行数，检查计数守恒，先生成 [24 组 victim 实验结果](results.csv)，随后重放 276 个合规设计并生成各程序 AMAT 和综合排名。[面积扫描、选型、图表及数据入口](DESIGN.md)

```bash
make test
bash experiments/run.sh
```

[experiment.py](experiment.py) 统一定义工作负载、缓存组合、面积预算和表格读写。重放和扫描共用这些定义。评分按 L1、L2 和 victim 条目数核对两批重放结果，绘图直接读取评分表。

## 从课程包重新采集与标定

将 `polybench-c-4.2.1-beta.tar.gz` 和 `cacti-master.tar.gz` 放在仓库上一级。自定义位置可分别设置 `POLYBENCH_ARCHIVE` 和 `CACTI_ARCHIVE`。额外依赖为 GCC/G++、GNU awk、binutils、gzip、Valgrind、允许关闭 ASLR 的 x86-64 Linux 环境。

```bash
bash experiments/collect.sh
bash experiments/calibrate.sh
bash experiments/run.sh
```

采集环境为 WSL2 Ubuntu、GCC 13.3.0、Valgrind 3.22.0。课程包 SHA-256 分别为 `426519ee8443a5f2175de6a3e9328cda8917a5e33053d0e8f59855ab56d689a4`（PolyBench）和 `2b66d0ec637d12ec2a10cba8fbab4f3f529081bcf11ad1d1047438979eab26cd`（CACTI）。原始 Lackey 日志含取指、初始化和打印。采集脚本以 `-O2 -fno-inline -fno-pie -no-pie` 编译，启用结果输出以保留计算，用 `nm -S` 取得各自 `kernel_*` 的机器码区间，只保留该区间指令产生的 L/S/M 记录。四个内核均从空缓存开始。不同时计入调用方及库函数自身执行的访存。归档中保存精确的压缩 trace 和解压后的摘要。另一个临时目录下独立重采时，四份行数逐项一致，但四份内容摘要都改变了。关闭 ASLR 也不足以保证不同启动环境的绝对地址完全相同。要逐项复查下表，直接重放归档；要研究重采差异，可用下方命令另外保存输入。[四份 trace 及清单](recorded/)

```bash
CAPTURE_DIR=/tmp/cs2202-recapture bash experiments/collect.sh
diff experiments/recorded/manifest.csv /tmp/cs2202-recapture/recorded/manifest.csv
```

| 程序 | 输入 | trace 行数 | 选型理由 |
|---|---|---:|---|
| gemm | SMALL | 1,348,201 | 矩阵乘法中的重复访问 |
| jacobi-2d | SMALL | 3,717,128 | 二维模板逐轮扫描 |
| nussinov | SMALL | 2,996,115 | 三角形动态规划中的多方向索引 |
| mvt | MEDIUM | 960,801 | 同一矩阵按行、列遍历；400 × 400 个 double 共 1,280,000 B，超过基线 L2 |

## CACTI 面积预算

全程采用课程包支持的 32 nm 工艺，64 B 行，沿用同一份 `cache.cfg` 模板。脚本用输出中的整体 **Cache height × width** 求每个缓存的占地。输出同时列出 DDR 接口的 `IO Area`，该项属于单独的接口模型。VC 按全相联、一个读写端口加一个搜索端口建模。单独的交换控制逻辑面积未估算。六个数组的命中时间和尺寸可回查 [CACTI 数值](cacti.csv) 与 [六份工具输出](cacti-output/)。

| 配置 | L1 / L2（容量、路数） | 关闭时面积 mm² | 加 8 项 mm² | 加 16 项 mm² |
|---|---|---:|---:|---:|
| base | 32 KiB、8 路 / 256 KiB、8 路 | **1.226686** | 1.290064 | 1.291776 |
| small | 16 KiB、4 路 / 128 KiB、8 路 | 0.693672 | 0.757049 | 0.758762 |

面积预算等于基线 L1 的 0.430416 加 L2 的 0.796271 mm²（合计按未舍入值计算）。基线加 VC 的两项仅用于开关对照，在结果中标为 `within_budget=0`。

## Victim cache 的开关对照

`--victim 0/8/16` 选择关闭或全相联 victim 容量（项）。L1 miss 才查启用的 VC。VC 命中则换回 L1，腾出的 L1 行移入 VC；VC miss 才查 L2，VC 满时丢弃最久未使用的一行。模型只计需求流量。下表固定 small 的 L1/L2，取同一程序的同一份 trace。最后一列在三个开关档位取值均相同。

| 程序 | 关闭时 L2 查询 | 8 项拦下的查询 | 16 项拦下的查询 | 主存需求请求 |
|---|---:|---:|---:|---:|
| gemm | 43,126 | 0 | 0 | 1,826 |
| jacobi-2d | 160,323 | 0 | 0 | 2,029 |
| nussinov | 67,673 | 1,205 | 1,519 | 1,179 |
| mvt | 190,702 | 25 | 47 | 40,125 |

- **nussinov** 的 1,519 次命中中，1,470 次对应 L1 冲突 miss，49 次对应容量 miss。16 项比 8 项多拦下 314 次 L2 查询。
- **mvt** 在 base-v0 中有 149,719 次 L1 冲突 miss，base-v16 仅拦下 49 次。3C 的冲突计数说明同容量全相联缓存能命中，8 或 16 项 victim 能否拦截还取决于重用之前它已接收多少次驱逐。base-v0 的 L2 有 19,521 次容量 miss，说明 MEDIUM 输入确实给 L2 施加了容量压力。
- **gemm、jacobi-2d** 在两套布局下均无 VC 命中。这两份 trace 的 L1 冲突 miss 也均为零。
- **查询收益与延迟**。四程序各自固定几何时，开关前后的 L2 miss 完全相同。串行模型里，即使交换耗时取零，开启 VC 的延迟增量仍为 `(VC 查询数 × VC 时延 − VC 命中数 × L2 时延) / 原始需求数`。small-v16 的收支平衡命中率为 0.3809 / 1.09833 = 34.68%；实际最高的 nussinov 为 2.24%，每次需求平均多 0.00805 ns。四个程序在现有两套布局中都无法通过串行 VC 降低 AMAT。这项同布局结论无需假设主存时延；跨布局排名与 80 ns 取值见[选型分析](DESIGN.md)。

每行结果含 trace 摘要、配置、面积与原始整数计数。`vc_capacity/conflict/compulsory` 按被拦下的 L1 miss 类型归因。`memory_requests` 等于 L2 需求 miss，未建模脏块写回。重放脚本逐行检查两级的 3C 之和、访问数和 `L2 查询 = L1 miss − VC 命中`，并核对同一几何各开关档位的 L1 计数一致。

## Cachegrind 对照

```bash
make test-cachegrind
# 重采短探针的计数 CSV
bash tests/check-cachegrind.sh > experiments/cachegrind-results.csv
```

这是验证数据，不是 PolyBench 主实验。已用 Ubuntu 24.04 x86-64 的 Valgrind 3.22.0 实跑，原始整数计数见 [cachegrind-results.csv](cachegrind-results.csv)。脚本先用 Lackey 记录同一静态非 PIE 探针的整个进程，并过滤工具提示，再用 Cachegrind 比较 D1、LL 的数据 miss（读加写）。探针启用显式的 I1/D1/LL 配置，普通读会参与退出状态，固定的代码和数据地址可独立复现。

- **对齐基线**。I1/D1 为 128 B 直接映射，LL 为 512 B 4 路，块为 64 B。两边 L1/D1 都为 5 次数据 miss，L2/LL 都为 3 次。
- **跨行访问**。从对齐块的第 63 个偏移读取两个字节。本项目为两次行查询，L1/L2 各 2 次 miss。Cachegrind 合并为一次引用，D1/LL 各 1 次 miss。
- **修改指令**。对一个地址执行 `incb`。本项目将 Lackey 的 `M` 拆为读后写，共两次需求操作。Cachegrind 记一次数据引用，双方各级 miss 均为 1。
- **共享 LL**。把 LL 改为 512 B 直接映射。探针跳到与首个数据块映射同组的新代码行，Cachegrind 的取指占用该组。D1 数据 miss 都为 3，Cachegrind 的 LL 数据 miss 为 3，本项目的数据专用 L2 miss 为 2。

[Valgrind Cachegrind 模拟说明](https://valgrind.org/docs/manual/cg-manual.html#cg-manual.sim-tech-specs)
