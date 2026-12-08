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

## 两级和 Cachegrind

`make test` 还用手算 trace 核对 L2 请求过滤、逐级 3C、跨行 `M`、空数据输入、3C 历史扩容和非法参数。安装 Valgrind 后，用 `make test-cachegrind` 运行对齐基线和三个差异探针。探针使用固定位置的 x86-64 汇编读写，对照数据和口径见 [实验文档](../experiments/README.md#cachegrind-对照)。
