# nb-lang — 语言运行时（Lua / TCC）

> ⚠️ **AI 生成 / 辅助创作：DeepSeek V4.1 Flash（已人工审查）**

Lua 5.4.7 与 TCC 0.9.28 的模块形态、源码与示例都在这里，随本仓库构建、发布为包
（`kind = lib`）。

## 这里有什么

| 路径 | 内容 | 产物 |
|---|---|---|
| `lua/` | Lua 5.4.7（模块 + 静态库） | `lua/build/nblua.nbl`、`lua/build/liblua.a` |
| `tcc/` | TCC 0.9.28（模块） | `tcc/build/nbtcc.nbl` |
| `lua/demo/` | luademo：装载 `nblua.nbl` 跑脚本 | `lua/demo/build/luademo.hpappdir/` |
| `lua/bin/` | nblua：静态链接 `liblua.a` 的整解释器 | `lua/bin/build/nblua.hpappdir/` |
| `tcc/demo/` | tccdemo：装载 `nbtcc.nbl`，编译并运行 C | `tcc/demo/build/tccdemo.hpappdir/` |

入口表、API 与边界见 [`lua/README.md`](lua/README.md)、[`tcc/README.md`](tcc/README.md)；
ABI ledger 在 `toolchain/abi/{nblua,nbtcc}.json`；发布包在
`nb-package-index/packages/libs/{nblua,nbtcc}/`。

## 构建

前置：同级 `../toolchain` 已就绪（`make bootstrap`，见 `toolchain/README.md`）。
交叉编译器是 `armtc-tools/arm-none-eabi-gcc`。

```bash
make -C lua        # -> lua/build/liblua.a + nblua.nbl
make -C tcc        # -> tcc/build/nbtcc.nbl
make -C lua/demo   # luademo 示例
make -C lua/bin    # nblua 整解释器
make -C tcc/demo   # tccdemo 示例
```

## 用法

应用通过生命周期句柄装载模块，入口按 ABI 用 `nb_lib_entry_checked()` 取：

```c
#include <nbapp.h>

nb_lib_ctx *c = nb_open_lib(&(const nb_lib_desc){
    "nblua.nbl", NBL_VER(1, 4), NB_LIB_APP_SCOPED});
if (!c) { /* nb_lib_last_error() */ }

nblua *(*op)(const nblua_mem *, unsigned) =
    nb_lib_entry_checked(c, 0);
/* 其余入口见 lua/README.md 与 toolchain/abi/nblua.json */
nb_close_lib(c);   /* 可省：nb_main 返回时 SDK 兜底关闭 */
```

`nblua_set_host()` / `nbtcc_set_host()` 装宿主回调表（nbapp 里就是 arena）；
所有分配走宿主给的分配器，退出时归还。模块不链接 libc：
`lua/port/nblua_libc.c` 与 `tcc/` 的 `hp_libc` 垫片提供所需符号。

## 约定

- 入口顺序是 ABI：只在末尾追加；追加抬 minor，改语义抬 major；
- 版发布流程：改 `toolchain/abi/<module>.json` 与代码 → `make -C <dir>` →
  产物拷进 `nb-package-index/packages/libs/<name>/<version>/payload/` → 重算哈希
  （见 `nb-package-index/README.md`）。

## 许可

仓库级 `LICENSE` 是 MIT。随源码分发的上游：`lua/src/` 是 Lua 5.4.7（MIT）；
`tcc/src/` 是 TCC 0.9.28（**LGPL-2.1**，见 `tcc/src/COPYING`）。
