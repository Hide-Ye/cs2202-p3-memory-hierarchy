# CS2202 P3 · Designing a Memory Hierarchy

给定一组程序，在固定硬件面积预算内找出平均访存时间（AMAT）最低的 L1/L2 缓存方案。

- [项目报告](report.pdf) · [8 分钟展示](slides.pdf) · [三人逐页讲解提示](REPORT-DRAFT.md#8-分钟分工与讲解提示)
- [课程要求](REQUIREMENTS.md)
- [任务与验收标准](TASKS.md)
- [技术方案与三人分工](PLAN.md)
- [基础测试及预期结果](tests/README.md)
- [实验框架和数据流](experiments/README.md)
- [过程记录与路线图](PROCESS.md)
- [报告、贡献预案与答辩练习](REPORT-DRAFT.md)

## 运行骨架

在 x86 Ubuntu 或 Windows WSL2 Ubuntu 上安装 C11 编译器、Make 和 Bash，然后在仓库根目录执行：

```bash
make test
./build/csim -s 1 -E 1 -b 2 -t tests/direct.trace
./build/csim -s 1 -E 1 -b 2 --l2 1,2,2 -t tests/direct.trace
```

单级样例输出为 `hits:3 misses:4 evictions:2`。`-s` 是组索引的位数，`-E` 是组内路数，`-b` 是块内偏移的位数。单级模式用 LRU 和写分配，逐行读取 trace，按 Cache Lab 口径忽略 `I` 并将 `M` 视为读后写。

加上 `--l2 <组索引位数>,<路数>,<块内偏移位数>` 开启两级和逐级 3C。当前两级使用相同块大小。输出包含原始需求操作数以及各级行访问、命中、未命中、驱逐和 3C。安装 Valgrind 后，可以用 `make test-cachegrind` 重跑短探针对照。

## 项目框架

```text
src/cache.h, cache.c  单级缓存核心，供 L1 和 L2 复用
src/csim.c            命令行、trace 重放与 L1/L2 查找顺序
src/threec.h, threec.c 历史集合、全相联 LRU 与逐级 3C
tests/                可手算的 trace、预期结果与回归脚本
experiments/          PolyBench → Valgrind → 模拟器 → AMAT 的实验接口
```

四份压缩 trace 和 CACTI 标定结果已归档。在 Ubuntu / WSL2 安装 Python 3.8+ 后，运行 `bash experiments/run.sh` 可重放既有 24 组 victim 对照与 276 个合规设计的四程序扫描。用 `--victim 8` 或 `--victim 16` 开启两级模式的 victim cache，默认关闭。标称 80 ns 下选择 8 KiB 直接映射 L1、128 KiB 两路 L2 和 128 B 行。[选型、图表和敏感性分析](experiments/DESIGN.md) · [实验结果与复现步骤](experiments/README.md)
