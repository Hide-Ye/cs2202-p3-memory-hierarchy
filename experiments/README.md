# 实验框架

在 x86 Ubuntu 或 WSL2 上先从仓库根目录运行 `make test`。模拟器的单级参考模式已经可用，后面的实验按以下顺序接入。

1. **采集**。用固定编译参数运行至少四个 PolyBench 程序，用 Valgrind Lackey 采集 trace。将本地大文件放在 `experiments/traces/`，记录程序、输入规模、编译/采集命令和 trace SHA-256。
2. **标定**。用 CACTI 求 i7 基线预算及各候选的面积、命中时间。将配置与测得数值整理成 `configs.csv`，使用稳定的 `config_id`。
3. **重放**。两级模式就绪后，使用同一份 trace 跑各候选。按 `workload,dataset,trace_id,config_id` 记录原始命中、未命中、3C 和 victim 计数到 `results.csv`。
4. **分析并复现**。按 [项目方案](../PLAN.md) 计算 AMAT 和主存延迟敏感性，跨过 L2 容量的输入单独核验。流程联通后用 `run.sh` 复现主要实验。目前的可运行入口为 `make test`。
