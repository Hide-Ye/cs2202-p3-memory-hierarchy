# CS2202 P3 · Designing a Memory Hierarchy

给定一组程序，在固定硬件面积预算内找出平均访存时间（AMAT）最低的 L1/L2 缓存方案。

- [课程要求](REQUIREMENTS.md)
- [任务与验收标准](TASKS.md)
- [技术方案与三人分工](PLAN.md)
- [基础测试及预期结果](tests/README.md)
- [实验框架和数据流](experiments/README.md)

## 运行骨架

在 x86 Ubuntu 或 Windows WSL2 Ubuntu 上安装 C11 编译器、Make 和 Bash，然后在仓库根目录执行：

```bash
make test
./build/csim -s 1 -E 1 -b 2 -t tests/direct.trace
```

样例输出为 `hits:3 misses:4 evictions:2`。`-s` 是组索引的位数，`-E` 是组内路数，`-b` 是块内偏移的位数。单级模式用 LRU 和写分配，逐行读取 trace，按 Cache Lab 口径忽略 `I` 并将 `M` 视为读后写。

## 项目框架

```text
src/cache.h, cache.c  单级缓存核心，供后续 L1/L2 和全相联对照复用
src/csim.c            命令行、trace 读取和单级统计
tests/                可手算的 trace、预期结果与回归脚本
experiments/          PolyBench → Valgrind → 模拟器 → AMAT 的实验接口
```

后续先接两级缓存和 3C（强制、容量、冲突）统计，再接 PolyBench 工作负载、CACTI 配置扫描和 victim cache。课程发放的 PDF 与依赖包从课程渠道获取。最终实验产出 `experiments/run.sh`、`experiments/results.csv`，再用结果写 `report.pdf` 和 `slides.pdf`。
