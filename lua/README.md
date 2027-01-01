# nblua — Lua 5.4.7 作为可装载库

Lua 5.4.7 的 HP Prime G1 移植，两种形态：

| 形态 | 产物 | 用途 |
|---|---|---|
| 模块 | `build/nblua.nbl` | 应用运行时 `nb_lib_open_req()` 装载 |
| 静态库 | `build/liblua.a` | 直接链接进应用（`bin/` 就是这么用的） |

```
src/                 Lua 5.4.7 源码
nblua.h              嵌入 API（内存表 + 9 个入口）
port/nblua_api.c     入口表实现
port/nblua_libc.c    Lua 需要的 libc 符号（无 libc 环境）
nbsetjmp.S           setjmp/longjmp（Lua 错误处理）
bin/                 nblua：静态链接的整解释器应用
demo/                luademo：通过模块装载并运行脚本
```

## 构建

```bash
make            # -> build/liblua.a 与 build/nblua.nbl（ABI 1.4）
```

## API

```c
#include <nbapp.h>
nb_lib_ctx *c = nb_open_lib(&(const nb_lib_desc){
    "nblua.nbl", NBL_VER(1, 4), NB_LIB_APP_SCOPED});
if (!c) { /* nb_lib_last_error() */ }

nblua *(*op)(const nblua_mem *, unsigned)      = nb_lib_entry_checked(c, 0);
int (*runbuf)(nblua *, const char *, unsigned, const char *) = nb_lib_entry_checked(c, 8);
/* …其它入口按 ABI 用 nb_lib_entry_checked(c, i) 取；顺序见 toolchain/abi/nblua.json */
nb_close_lib(c);   /* 也可省略：nb_main 返回时 SDK 兜底关闭 */
```

`nblua_set_output(sink)` 装 print 输出的去处（`set_out`）；`nblua_eval(line)`
是**一行 REPL**：先试 `return <line>`（是表达式就把值按 `\t` 分隔打到 sink，
跟 Lua 自己的 REPL 一样），编译不过再当语句跑。REPL 就靠它。

`nblua_mem` 的 `alloc/free/realloc` 由调用方给（nbapp 里就是 arena）；预算由
`nblua_open(mem, budget)` 限制，超出返回 `NBLUA_E_MEM`。`nblua_run()` 返回
0 成功、`NBLUA_E_SYNTAX`、`NBLUA_E_RUN`、`NBLUA_E_MEM`；错误文本用
`nblua_last_error()` 取。

## 边界

- 标准库打开 `base/string/table/math/coroutine`，不含 `io`/`os`；
- 入口顺序是 ABI（`toolchain/abi/nblua.json`）。
