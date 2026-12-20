# nb-lang — 语言运行时

TCC 与 Lua 的库形态都在这里，随本仓库构建、发布为包（`kind = lib`）。
`prime-lua/`、`prime-tcc/` 是历史的应用形态（独立仓库），不再作为发布来源。

| 路径 | 是什么 | 产物 | 入口 |
|---|---|---|---|
| `lua/` | Lua 5.4.7（模块 + 静态库） | `build/nblua.nbl`、`build/liblua.a` | `nblua_open/close/run/last_error/stats` |
| `tcc/` | TCC 0.9.28（模块） | `build/nbtcc.nbl` | `nbtcc_version/set_host/compile/error/release` |

两者的稳定 API 见各自 README 与头文件（`lua/nblua.h`、`tcc/nbtcc.h`），ABI
ledger 在 `toolchain/abi/{nblua,nbtcc}.json`，包在
`nb-package-index/packages/libs/{nblua,nbtcc}/1.0/`。

```bash
make -C lua      # 模块 + 静态库
make -C tcc      # 模块
```

## 约定

- 入口顺序是 ABI：只在末尾追加，追加抬 minor，改语义抬 major；
- 所有分配走宿主给的分配器（nbapp 里是 arena），退出时归还；
- 不链接 libc：`lua/port/nblua_libc.c` 与 `tcc/` 的 `hp_libc` 垫片提供所需符号。

`prime-lua/`、`prime-tcc/` 仍保留（`nb-lang/.gitignore` 排除），待合并历史。
