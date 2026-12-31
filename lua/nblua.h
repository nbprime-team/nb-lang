/* nblua.h -- embedding API for Lua 5.4 on HP Prime G1. */
#ifndef NBLUA_H
#define NBLUA_H
#include <stddef.h>

typedef void * (*nblua_alloc_fn)(unsigned);
typedef void   (*nblua_free_fn)(void *);
typedef void * (*nblua_realloc_fn)(void *, unsigned);

typedef struct nblua_mem {
    nblua_alloc_fn   alloc;
    nblua_free_fn    free;
    nblua_realloc_fn realloc;      /* may be 0: alloc+copy+free is used */
} nblua_mem;

typedef struct nblua nblua;

enum { NBLUA_E_ARG = 1, NBLUA_E_SYNTAX = 2, NBLUA_E_RUN = 3, NBLUA_E_MEM = 4 };

nblua *nblua_open(const nblua_mem *mem, unsigned budget);
void   nblua_close(nblua *S);
int    nblua_run(nblua *S, const char *code, const char *name);
/* 同上，但显式给长度：用来跑 lua 字节码（string.dump 的产物，里面有 NUL，
 * strlen 走不通）。ABI 1.4 追加。 */
int    nblua_runbuf(nblua *S, const char *code, unsigned len, const char *name);
const char *nblua_last_error(nblua *S);
void   nblua_stats(nblua *S, unsigned *used, unsigned *peak);
/* install the print() sink (may be 0 to discard) */
void   nblua_set_output(void (*sink)(const char *s, size_t n));
/* one REPL line: `return <line>` if it is an expression (its value(s) go to
 * the sink), otherwise run it as a statement.  0 or an NBLUA_E_* code. */
int    nblua_eval(nblua *S, const char *line);

/* 宿主函数桥：脚本里调 host(name, 数字..., 字符串?) -> C 回调。
 * 回调签名见 nblua_host_fn；返回 0 = 成功（sout 里的字符串交给 Lua），
 * 非 0 = 失败（Lua 拿到 nil）。没有装回调时 host() 恒返回 nil。 */
typedef int (*nblua_host_fn)(const char *name, int nargs, const double *args,
                             const char *sarg, int sarglen,
                             char *sout, unsigned scap);
void   nblua_set_host(nblua_host_fn fn);
#endif
