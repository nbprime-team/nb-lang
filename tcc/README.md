# nbtcc — TCC 作为可装载库

TCC 0.9.28 的 HP Prime G1 移植，封装成 NBL2 模块：应用用 `nb_open_lib()` 装载后
按索引调用，把 C 源码编译成 ELF。

```
src/                 TCC 源码（tinycc-mob，随本仓库分发）
nbtcc.h              稳定 API（宿主表 + 5 个入口）
nbtcc_api.c          入口表实现
nbtcc_libc.c         malloc/free/realloc/calloc 改走宿主 arena
nbtcc_svc.S          SVC 包装 + setjmp/longjmp
tccdefs.py           include/tccdefs.h → tccdefs_.h
demo/                tccdemo：装载模块、编译、记录内存与耗时
```

## 构建

```bash
make            # -> build/nbtcc.nbl（ABI 1.0，5 个入口）
make size
```

`src/config.h` 是手写的目标配置（ARM926EJ-S、EABI、软浮点）；`src/tccdefs_.h`
由 `tccdefs.py` 生成。

## API

```c
#include <nbapp.h>
nb_lib_ctx *c = nb_open_lib(&(const nb_lib_desc){
    "nbtcc.nbl", NBL_VER(1, 0), NB_LIB_APP_SCOPED});
if (!c) { /* nb_lib_last_error() */ }

unsigned (*ver)(void)               = nb_lib_entry_checked(c, 0);  /* nbtcc_version */
int (*set_host)(const nbtcc_host *) = nb_lib_entry_checked(c, 1);
int (*compile)(const char *, const char *, const char *,
               const char *const *, int) = nb_lib_entry_checked(c, 2);
const char *(*err)(void)            = nb_lib_entry_checked(c, 3);
void (*release)(void)               = nb_lib_entry_checked(c, 4);
nb_close_lib(c);
```

宿主表（`nbtcc.h`）：`abi`、`alloc`、`free`、`realloc`、`alloc_size`、`log`。
模块所有分配都走宿主表，所以落在调用方的 arena 里；`nbtcc_compile()` 的输出是
一个 ELF 文件（`-nostdlib -shared -Wl,-e,<entry>`）。

## 边界

- 只编译、不运行：产出的 ELF 由调用方决定怎么装载；
- 入口顺序是 ABI（`toolchain/abi/nbtcc.json`），重排/删除会在构建期被拒绝；
- `tcc.o` 必须 `-O0`（`-O1/-O2` 下 TCC 在预定义阶段报重复定义）。
