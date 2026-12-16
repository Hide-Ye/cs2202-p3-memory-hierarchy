# 基础测试

用 Ubuntu 或 WSL2，在仓库根目录运行 `make test` 验证本项目的模拟器。核对课程参考工具时，可以运行：

```bash
bash tests/check-reference.sh /path/to/csim-ref
```

| 文件 | s / E / b | 命中 | 未命中 | 驱逐 | 检查内容 |
|---|---|---:|---:|---:|---|
| `direct.trace` | 1 / 1 / 2 | 3 | 4 | 2 | 忽略取指，地址偏移，同块命中，Modify 拆成读写 |
| `conflict.trace` | 1 / 1 / 2 | 0 | 4 | 3 | 两块映射到同组，3C 为 2 次强制、2 次冲突 |
| `lru.trace` | 1 / 2 / 2 | 2 | 4 | 2 | 命中更新最近使用记录，3C 为 3 次强制、1 次冲突 |
| `capacity.trace` | 1 / 2 / 2 | 0 | 6 | 2 | 共访问 5 个不同块，3C 为 5 次强制、1 次容量 |
| `instruction-only.trace` | 1 / 1 / 2 | 0 | 0 | 0 | 纯指令访问的 trace |

参数 `s` 和 `b` 是组数与块字节数的以 2 为底对数。3C 值为手算预期，脚本核对的是 `csim-ref` 提供的 hit、miss、eviction 三项。同一脚本也接受本项目的 `./build/csim`，`make test` 即调用该脚本。

## 4 B 行下的两级缓存边界测试

[两级回归脚本](check-hierarchy.sh) 还检查 L2 请求过滤、逐级 3C、跨行 `M`、空数据输入、3C 历史扩容和非法参数。下面两个用例专门检查普通读 `L` 的最后一个字节。两例各自从空缓存开始，行大小均为 4 B，L1 两组直接映射，L2 两组两路，关闭 victim。

```bash
make test
for f in tests/edge-{fit,split}.trace; do
  ./build/csim -s 1 -E 1 -b 2 --l2 1,2,2 -t "$f"
done
```

最后一个字节的地址为 `起址 + 长度 − 1`。块 0 包含地址 0–3，块 1 包含地址 4–7。按实际访问顺序手算如下。

| 轨迹与读请求 | 本次查询的字节地址 | 块号 | L1 | L2 |
|---|---|---:|---|---|
| 两例各自先读 `L 0,1` | 0 | 0 | 强制未命中 | 强制未命中 |
| [edge-fit](edge-fit.trace) 的 `L 2,2` | 2–3 | 0 | 命中 | 不查询 |
| [edge-split](edge-split.trace) 的 `L 3,2`，前一字节 | 3 | 0 | 命中 | 不查询 |
| 同一次 `L 3,2`，后一字节 | 4 | 1 | 强制未命中 | 强制未命中 |

两例各有 **2 次原始需求**。行尾例的 L1/L2 查询次数为 **2/1**，跨行例为 **3/2**。跨行时块 0 已预热，只有首次访问的块 1 需要下传。两例的 L1 均命中 1 次，L2 均命中 0 次。每级的未命中均为强制未命中，容量、冲突和驱逐计数均为 0。

## 64 B 行下的 Cachegrind 计数差异

在 x86-64 Ubuntu 或 WSL2 Ubuntu 安装 Valgrind 后，从仓库根目录运行以下命令。`make -s` 省去命令回显，方便用 `diff` 逐行对比[归档数据](../experiments/cachegrind-results.csv)。

```bash
valgrind --version
set -o pipefail
make -s test-cachegrind | diff -u experiments/cachegrind-results.csv -
```

[探针脚本](check-cachegrind.sh) 用 Lackey 和 Cachegrind 分别运行同一个[静态程序](cachegrind-probe.S)。此处换用 **64 B 行**，I1 和 D1 各 128 B、直接映射，LL 为 512 B，前三项四路，最后一项直接映射。表内均为次数，斜线左侧是模拟器，右侧是 Cachegrind。末级只比较数据未命中 `DLmr + DLmw`，不把取指未命中 `ILmr` 加入结果。

| 探针 | 原始需求 / 数据引用 | L1 / D1 未命中 | L2 / LL 数据未命中 | 计数依据 |
|---|---:|---:|---:|---|
| `aligned` | 6 / 6 | 5 / 5 | 3 / 3 | 6 次对齐访问涉及 3 个数据块，两个模型的计数一致。 |
| `cross_line` | 1 / 1 | 2 / 1 | 2 / 1 | 从偏移 63 读 2 B，两行都冷。模拟器按行计两次未命中，Cachegrind 对这次引用只计一次。 |
| `modify` | 2 / 1 | 1 / 1 | 1 / 1 | `incb` 在 Lackey 中为 `M`。模拟器先读后写，写命中刚读入的行。Cachegrind 只记一次读引用。 |
| `shared_ll` | 3 / 3 | 3 / 3 | 2 / 3 | 两个数据块在 D1 中相互驱逐，末级是否与取指共享决定第三次读能否命中。 |

**定位共享末级的差异。** 三次读取依次访问 `data`、`data+128`、`data`。两个数据块映射到 D1 的同一组，在 8 组的直接映射末级却分别占组 0 和组 2。模拟器的 L2 只存数据，第三次读仍能命中。Cachegrind 在第三次读之前先取跳转目标 `next_code_line` 的指令。该代码行也映射到末级组 0，挤出了 `data`，因此多出一次数据未命中。

**单独改变一个条件。** 用 Valgrind 3.22.0 在两份临时探针中分别做了以下对照。其余缓存参数保持不变。

- 将 `CROSS_LINE` 的读取起点从 `data+63` 移到 `data+62`，仍读 2 B。这次只触及一行，两级未命中都从 2/1 变为 1/1。
- 将 `SHARED_LL` 跳转目标前的 `.balign 512` 改为 `.balign 64`。本次构建中目标代码行移到末级组 1，三次数据读取地址不变。L1/D1 仍为 3/3，L2/LL 数据未命中从 2/3 变为 2/2。

[Cachegrind 模拟规则](https://valgrind.org/docs/manual/cg-manual.html#cg-manual.sim-tech-specs) · [实验环境与探针说明](../experiments/README.md#cachegrind-对照)
