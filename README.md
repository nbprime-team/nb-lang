# nb-lang — 语言运行时（Lua / TCC）

> ⚠️ **DeepSeek AI 生成 / 辅助创作（未人工审查）**

TCC 与 Lua 的库形态都在这里，随本仓库构建、发布为包（`kind = lib`）。
`prime-lua/`、`prime-tcc/` 是历史的应用形态（独立仓库），不再作为发布来源。

## 这里有什么

| 路径 | 是什么 | 产物 | 入口 |
|---|---|---|---|
| `lua/` | Lua 5.4.7（模块 + 静态库） | `lua/build/nblua.nbl`、`lua/build/liblua.a` | 9 个：`nblua_open/close/run/last_error/stats/set_output/eval/set_host/runbuf` |
| `tcc/` | TCC 0.9.28（模块） | `tcc/build/nbtcc.nbl` | 5 个：`nbtcc_version/set_host/compile/error/release` |
| `lua/demo/` | luademo：装载 `nblua.nbl` 跑脚本 | `lua/demo/build/luademo.hpappdir/` | — |
| `lua/bin/` | nblua：静态链接 `liblua.a` 的整解释器 | `lua/bin/build/nblua.hpappdir/` | — |
| `tcc/demo/` | tccdemo：装载 `nbtcc.nbl`，编译并运行 C | `tcc/demo/build/tccdemo.hpappdir/` | — |
| `prime-lua/`、`prime-tcc/` | 历史应用形态（旧独立仓库，`.gitignore` 排除） | — | — |

稳定 API 见 `lua/nblua.h`、`tcc/nbtcc.h`；ABI ledger 在
`toolchain/abi/{nblua,nbtcc}.json`；发布包在
`nb-package-index/packages/libs/{nblua,nbtcc}/1.0/`。
每个模块的入口表、语义与边界见 [`lua/README.md`](lua/README.md)、
[`tcc/README.md`](tcc/README.md)。

## 怎么构建

前置：同级 `../toolchain` 已就绪（`make bootstrap`，见 `toolchain/README.md`）。
两个 Makefile 默认 `SDK ?= ../../toolchain`（相对 `lua/`、`tcc/` 子目录），
交叉编译器是 `armtc-tools/arm-none-eabi-gcc`。

```bash
make -C lua      # -> lua/build/liblua.a + lua/build/nblua.nbl
make -C tcc      # -> tcc/build/nbtcc.nbl
```

可跑示例（同样需要 `../toolchain`，产物在各自的 `build/*.hpappdir/`）：

```bash
make -C lua/demo   # luademo：模块装载
make -C lua/bin    # nblua：整解释器
make -C tcc/demo   # tccdemo：编译 + 运行 C
```

## 怎么用

```c
nb_lib lib;
nb_lib_open_req(&lib, "nblua.nbl", NBL_VER(1, 0));
nblua *(*op)(const nblua_mem *, unsigned) = nb_lib_entry(&lib, 0);
```

按索引取入口，索引与顺序就是 ABI。完整入口表、参数与返回值见
`lua/README.md` / `tcc/README.md`。
`nblua_set_host()` / `nbtcc_set_host()` 装宿主的回调表（nbapp 里就是 arena）。

## 从这里开始

1. 读 `lua/README.md` 的「API」「边界」两节；
2. 跑 `make -C lua/demo`，把 `build/luademo.hpappdir/` 拷到 `C:\DATA\`；
3. 要改 / 加入口：先改 `toolchain/abi/<module>.json`，构建期会校验；
4. 发版：产物拷进 `nb-package-index/packages/libs/<name>/<version>/payload/`，
   重算哈希（见 `nb-package-index/README.md`）。

## 约定

- 入口顺序是 ABI：只在末尾追加，追加抬 minor，改语义抬 major；
- 所有分配走宿主给的分配器（nbapp 里是 arena），退出时归还；
- 不链接 libc：`lua/port/nblua_libc.c` 与 `tcc/` 的 `hp_libc` 垫片提供所需符号。

## 许可

仓库级 `LICENSE` 是 MIT（`Copyright (c) 2026 Nbprime`）。随源码分发的上游：
`lua/src/` 是 Lua 5.4.7（MIT，见文件头 Copyright 声明）；
`tcc/src/` 是 TCC 0.9.28（**LGPL-2.1**，见 `tcc/src/COPYING` 与各源文件头）。
