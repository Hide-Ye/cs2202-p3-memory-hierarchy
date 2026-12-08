# 实验框架

在 x86 Ubuntu 或 WSL2 上从仓库根目录运行 `make test`。单级参考模式与数据专用的两级/3C 模式已经可以运行。

1. **采集**。用固定编译参数运行至少四个 PolyBench 程序，用 Valgrind Lackey 采集 trace。将本地大文件放在 `experiments/traces/`，记录程序、输入规模、编译/采集命令和 trace SHA-256。
2. **标定**。用 CACTI 求 i7 基线预算及各候选的面积、命中时间。将配置与测得数值整理成 `configs.csv`，使用稳定的 `config_id`。
3. **重放**。同一份 trace 用两级模式跑各候选。按 `workload,dataset,trace_id,config_id` 记录原始命中、未命中和 3C。加入增强后也保存 victim 命中及其分类。
4. **分析并复现**。按 [项目方案](../PLAN.md) 计算 AMAT 和主存延迟敏感性，跨过 L2 容量的输入单独核验。流程联通后用 `run.sh` 复现主要实验，并生成主实验 `results.csv`。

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
