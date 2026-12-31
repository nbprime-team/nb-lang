/* nblua_api.c -- a small embedding API for Lua 5.4 on this platform.
 *
 * Two consumers are planned from the same object files:
 *   - a static library linked into an application (the "binary" form, an
 *     .hpappdir that runs scripts);
 *   - a loadable module (nblua.nso) another application opens at run time.
 *
 * The point of writing it down here is the allocator: Lua never sees libc.
 * Every allocation goes through a caller-supplied function, which in an nbapp
 * is nb_alloc/nb_free from the arena.  That is what keeps a script from
 * silently growing the firmware heap.
 */
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <stddef.h>
#include "nblua.h"

/* 我们的 libc 面很小，声明就在这里，避免拉进 <string.h> */
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);

struct nblua {
    lua_State *L;
    unsigned used, peak, limit;
    nblua_alloc_fn   memalloc;
    nblua_free_fn    memfree;
    nblua_realloc_fn memrealloc;
};

static void *l_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    struct nblua *S = (struct nblua *)ud;
    void *p;

    if (nsize == 0) {
        if (ptr) { S->used -= (unsigned)osize; S->memfree(ptr); }
        return 0;
    }
    if (nsize > osize && S->used + (unsigned)(nsize - osize) > S->limit)
        return 0;                              /* over budget: Lua raises ERR MEM */
    if (!ptr) {
        p = S->memalloc((unsigned)nsize);
        if (!p) return 0;
        S->used += (unsigned)nsize;
    } else if (S->memrealloc) {
        p = S->memrealloc(ptr, (unsigned)nsize);
        if (!p) return 0;
        S->used = S->used - (unsigned)osize + (unsigned)nsize;
    } else {
        p = S->memalloc((unsigned)nsize);
        if (!p) return 0;
        memcpy(p, ptr, osize < nsize ? osize : nsize);
        S->memfree(ptr);
        S->used = S->used - (unsigned)osize + (unsigned)nsize;
    }
    if (S->used > S->peak) S->peak = S->used;
    return p;
}

/* 未保护错误（panic）会把控制权交给 abort()——nblua_libc.c 里的 abort 过去是
 * for(;;){}（死循环，真机 = 看门狗重启）。这里给 abort 一条退路：setjmp 过的
 * 地方（nblua_open / nblua_eval）用 longjmp 接住，变成普通的失败返回。 */
extern int  setjmp(void *env);
extern void longjmp(void *env, int val);

unsigned g_nblua_jmp[16];
int      g_nblua_armed;

void nblua_panic_abort(void)
{
    if (g_nblua_armed) { g_nblua_armed = 0; longjmp(g_nblua_jmp, 1); }
    for (;;) { }
}

static int  panic_impl(lua_State *L);
static int  l_host(lua_State *L);

nblua *nblua_open(const nblua_mem *mem, unsigned budget)
{
    struct nblua *S;
    void *raw;

    if (!mem || !mem->alloc || !mem->free) return 0;
    raw = mem->alloc((unsigned)sizeof(struct nblua));
    if (!raw) return 0;
    S = (struct nblua *)raw;
    S->memalloc = mem->alloc;
    S->memfree = mem->free;
    S->memrealloc = mem->realloc;
    S->used = 0; S->peak = 0; S->limit = budget ? budget : (256u * 1024u);
    g_nblua_armed = 1;
    if (setjmp(g_nblua_jmp)) {
        g_nblua_armed = 0;
        return 0;                  /* 打开中途出错（多半是内存不够）——别重启 */
    }
    S->L = lua_newstate(l_alloc, S);
    if (!S->L) { g_nblua_armed = 0; mem->free(raw); return 0; }
    lua_atpanic(S->L, panic_impl);
    luaL_openlibs(S->L);           /* 没有它 print/table/string 都不存在 */
    lua_pushcfunction(S->L, l_host);
    lua_setglobal(S->L, "host");
    g_nblua_armed = 0;
    return S;
}

static int panic_impl(lua_State *L) { (void)L; return 0; }

/* ---- 宿主函数桥 ---- */
static nblua_host_fn g_hostfn;

void nblua_set_host(nblua_host_fn fn) { g_hostfn = fn; }

static int l_host(lua_State *L)
{
    const char *name = luaL_checkstring(L, 1);
    int top = lua_gettop(L);
    double args[8];
    int na = 0, i;
    const char *sarg = "";
    int sarglen = 0;
    char sout[192];

    for (i = 2; i <= top; i++) {
        int t = lua_type(L, i);
        if (t == LUA_TNUMBER) {
            if (na < 8) args[na++] = (double)lua_tonumber(L, i);
        } else if (t == LUA_TSTRING) {
            sarg = lua_tolstring(L, i, (size_t *)&sarglen);
            if (sarglen < 0) sarglen = 0;
        }
    }
    sout[0] = 0;
    if (!g_hostfn ||
        g_hostfn(name, na, args, sarg, sarglen, sout, (unsigned)sizeof sout) != 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, sout);
    return 1;
}

/* print() in a script goes through fwrite(..., stdout); the sink is installed
 * by the host so the app can show the script's output. */
extern void (*nblua_out_sink)(const char *, size_t);
void nblua_set_output(void (*sink)(const char *, size_t))
{
    nblua_out_sink = sink;
}

void nblua_close(nblua *S)
{
    if (!S) return;
    if (S->L) lua_close(S->L);
    S->memfree(S);
}

static int nblua_runbuf_body(nblua *S, const char *code, unsigned len,
                             const char *name)
{
    int rc;
    if (luaL_loadbuffer(S->L, code, (size_t)len, name ? name : "=script") != LUA_OK)
        return NBLUA_E_SYNTAX;
    rc = lua_pcall(S->L, 0, 0, 0);
    if (rc == LUA_OK) return 0;
    if (rc == LUA_ERRMEM) return NBLUA_E_MEM;
    return NBLUA_E_RUN;
}

int nblua_runbuf(nblua *S, const char *code, unsigned len, const char *name)
{
    int rc;
    if (!S || !S->L || !code) return NBLUA_E_ARG;
    g_nblua_armed = 1;
    if (setjmp(g_nblua_jmp)) {
        g_nblua_armed = 0;
        return NBLUA_E_RUN;
    }
    rc = nblua_runbuf_body(S, code, len, name);
    g_nblua_armed = 0;
    return rc;
}

int nblua_run(nblua *S, const char *code, const char *name)
{
    if (!code) return NBLUA_E_ARG;
    return nblua_runbuf(S, code, (unsigned)strlen(code), name);
}

/* entry 6 (ABI 1.2): one REPL line.
 *
 * Try `return <line>` first: if it compiles, an expression prints its
 * value(s) through the same sink print() uses (tab-separated, like Lua's own
 * REPL).  If it does not compile, run the line as a statement. */
static char g_evalbuf[1024];

static void eval_out(const char *s, unsigned n)
{
    if (nblua_out_sink && s && n) nblua_out_sink(s, n);
}

static int nblua_eval_body(nblua *S, const char *line)
{
    unsigned n, i, nres;
    int rc;

    n = (unsigned)strlen(line);
    if (n + 8 < (unsigned)sizeof g_evalbuf) {
        memcpy(g_evalbuf, "return ", 7);
        memcpy(g_evalbuf + 7, line, n + 1);
        if (luaL_loadbuffer(S->L, g_evalbuf, n + 7, "=stdin") == LUA_OK) {
            rc = lua_pcall(S->L, 0, LUA_MULTRET, 0);
            if (rc != LUA_OK)
                return rc == LUA_ERRMEM ? NBLUA_E_MEM : NBLUA_E_RUN;
            nres = (unsigned)lua_gettop(S->L);
            for (i = 1; i <= nres; ++i) {
                const char *s = luaL_tolstring(S->L, (int)i, 0);
                if (s) {
                    if (i > 1) eval_out("\t", 1);
                    eval_out(s, (unsigned)strlen(s));
                }
                lua_pop(S->L, 1);
            }
            lua_settop(S->L, 0);
            if (nres) eval_out("\n", 1);
            return 0;
        }
        lua_settop(S->L, 0);          /* drop the load error, try a statement */
    }
    return nblua_run(S, line, "=stdin");
}

int nblua_eval(nblua *S, const char *line)
{
    int rc;
    if (!S || !S->L || !line) return NBLUA_E_ARG;
    lua_settop(S->L, 0);           /* 上一次失败留下的错误对象别攒着 */
    g_nblua_armed = 1;
    if (setjmp(g_nblua_jmp)) {
        g_nblua_armed = 0;
        lua_settop(S->L, 0);
        return NBLUA_E_RUN;
    }
    rc = nblua_eval_body(S, line);
    g_nblua_armed = 0;
    return rc;
}

const char *nblua_last_error(nblua *S)
{
    if (!S || !S->L) return "no state";
    return lua_tostring(S->L, -1);
}

void nblua_stats(nblua *S, unsigned *used, unsigned *peak)
{
    if (!S) return;
    if (used) *used = S->used;
    if (peak) *peak = S->peak;
}
