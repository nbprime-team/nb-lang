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
const char *nblua_last_error(nblua *S);
void   nblua_stats(nblua *S, unsigned *used, unsigned *peak);
/* install the print() sink (may be 0 to discard) */
void   nblua_set_output(void (*sink)(const char *s, size_t n));
/* one REPL line: `return <line>` if it is an expression (its value(s) go to
 * the sink), otherwise run it as a statement.  0 or an NBLUA_E_* code. */
int    nblua_eval(nblua *S, const char *line);
#endif
