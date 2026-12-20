# nblua — Lua 5.4.7 作为可装载库

Lua 5.4.7 的 HP Prime G1 移植，两种形态：

| 形态 | 产物 | 用途 |
|---|---|---|
| 模块 | `build/nblua.nbl` | 应用运行时 `nb_lib_open_req()` 装载 |
| 静态库 | `build/liblua.a` | 直接链接进应用（`bin/` 就是这么用的） |

```
src/                 Lua 5.4.7 源码
nblua.h              嵌入 API（内存表 + 7 个入口）
port/nblua_api.c     入口表实现
port/nblua_libc.c    Lua 需要的 libc 符号（无 libc 环境）
nbsetjmp.S           setjmp/longjmp（Lua 错误处理）
bin/                 nblua：静态链接的整解释器应用
demo/                luademo：通过模块装载并运行脚本
```

## 构建

```bash
make            # -> build/liblua.a 与 build/nblua.nbl（ABI 1.2）
```

## API

```c
nb_lib lib;
nb_lib_open_req(&lib, "nblua.nbl", NBL_VER(1, 0));
nblua *(*op)(const nblua_mem *, unsigned) = nb_lib_entry(&lib, 0);
void (*cl)(nblua *)                       = nb_lib_entry(&lib, 1);
int (*run)(nblua *, const char *, const char *) = nb_lib_entry(&lib, 2);
const char *(*err)(nblua *)               = nb_lib_entry(&lib, 3);
void (*stats)(nblua *, unsigned *, unsigned *) = nb_lib_entry(&lib, 4);
void (*set_out)(void (*)(const char *, size_t)) = nb_lib_entry(&lib, 5);
int  (*eval)(nblua *, const char *)       = nb_lib_entry(&lib, 6);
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
