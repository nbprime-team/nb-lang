# nb-lang — 两条语言路线

这个目录本身不放代码，只是两条路线的入口。状态以各自仓库为准，这里不重复。

| 路线 | 位置 | 形态 |
|---|---|---|
| Lua 5.4.7 | [`prime-lua/`](../prime-lua/README.md) | 解释器 + 设备侧脚本 |
| C（TCC 0.9.27） | [`prime-tcc/`](../prime-tcc/README.md) | 片上编译 + 装载 |

两者都走同一套装载契约（`toolchain/sdk`），差异只在语言运行时本身。
