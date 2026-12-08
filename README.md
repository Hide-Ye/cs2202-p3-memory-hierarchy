# CS2202 P3 · Designing a Memory Hierarchy

目标：给定一组程序，在固定的硬件面积预算内找出平均访存时间（AMAT）最低的 L1/L2 缓存方案。

- [课程要求](REQUIREMENTS.md)
- [任务与验收标准](TASKS.md)
- [技术方案与三人分工](PLAN.md)
- [基础测试及预期结果](tests/README.md)

## 开始

实验环境为 x86 Ubuntu 22.04/24.04 或 Windows WSL2 Ubuntu。需要 C 编译工具链、Python 3、Valgrind、课程发放的 Cache Lab 参考工具及 PolyBench/C 4.2.1、CACTI。

目前可以用 `bash tests/check-reference.sh /path/to/csim-ref` 核对初始测试数据。这些短 trace 是本仓库编写的，用于建立单级模拟器基线。课程提供的 PDF、压缩包从课程渠道获取。

课程最终交付还包括 `src/`、`experiments/run.sh`、`experiments/results.csv`、`report.pdf` 和 `slides.pdf`。查看任务清单了解各项完成标准。
