/* nbtcc_api.c -- the stable entry table of the TCC module.
 *
 * Entry order is the ABI; see toolchain/abi/nbtcc.json.  Everything here
 * is the thin adapter between the host table and libtcc. */
#include "nbtcc.h"
#include "libtcc.h"
#include <stddef.h>

static const nbtcc_host *g_host;
static char g_err[256];

/* TCC reports errors by calling exit(); as a library it must not take the
 * host down.  exit/abort longjmp back to the compile call instead. */
extern int  setjmp(void *env);
extern void longjmp(void *env, int val);
static unsigned g_exit_env[10];

void exit(int code) { longjmp(g_exit_env, code ? code : 1); }
void abort(void)    { longjmp(g_exit_env, 1); }

static void err_set(const char *s)
{
    unsigned i = 0;
    if (!s) { g_err[0] = 0; return; }
    while (s[i] && i + 1 < sizeof g_err) { g_err[i] = s[i]; ++i; }
    g_err[i] = 0;
}

static void err_append(const char *s)
{
    unsigned n = 0;
    if (!s) return;
    while (g_err[n]) ++n;
    while (*s && n + 1 < sizeof g_err) g_err[n++] = *s++;
    g_err[n] = 0;
}

static void on_error(void *opaque, const char *msg)
{
    (void)opaque;
    err_append(msg);
}

unsigned nbtcc_version(void)
{
    return NBTCC_VER(NBTCC_ABI_MAJOR, NBTCC_ABI_MINOR);
}

int nbtcc_set_host(const nbtcc_host *host)
{
    if (!host || host->abi != NBTCC_HOST_ABI) return -1;
    if (!host->alloc || !host->free) return -1;
    g_host = host;
    return 0;
}

/* TCC 的输出类型由 opts 里的 -shared 决定：DLL 才会生成 R_ARM_RELATIVE。
 * 但 tcc_set_output_type() 必须被调用（它建 section），而 TCCState 是不透明
 * 的——所以这里自己扫一遍 opts。 */
static int opts_want_shared(const char *opts)
{
    const char *p = opts;
    while (p && *p) {
        if (p[0] == '-' && p[1] == 's' && p[2] == 'h' && p[3] == 'a' &&
            p[4] == 'r' && p[5] == 'e' && p[6] == 'd')
            return 1;
        ++p;
    }
    return 0;
}

int nbtcc_compile(const char *src, const char *out_path, const char *opts,
                  const char *const *files, int nfiles)
{
    TCCState *s;
    int rc = 0, i;

    if (!g_host || !src || !out_path) return -1;
    g_err[0] = 0;

    if (setjmp(g_exit_env) != 0) {
        err_append("compilation failed");
        return -3;
    }

    s = tcc_new();
    if (!s) return -2;

    tcc_set_error_func(s, NULL, on_error);
    if (opts) tcc_set_options(s, opts);
    /* 输出类型由 opts 决定（`-shared` -> DLL，TCC 才会生成 R_ARM_RELATIVE
     * 重定位）。强制 EXE 会把字符串等数据地址解析成链接期绝对 vaddr，
     * 加载到任意基址后全是野指针。必须调 tcc_set_output_type：它建 section。 */
    if (tcc_set_output_type(s, opts_want_shared(opts) ? TCC_OUTPUT_DLL
                                                      : TCC_OUTPUT_EXE) < 0) {
        rc = -5;
        goto done;
    }
    if (tcc_compile_string(s, src) < 0) { rc = -3; goto done; }
    for (i = 0; i < nfiles; ++i) {
        if (tcc_add_file(s, files[i]) < 0) { rc = -4; goto done; }
    }
    if (tcc_output_file(s, out_path) < 0) { rc = -4; goto done; }
done:
    tcc_delete(s);
    return rc;
}

const nbtcc_host *nbtcc_host_get(void)
{
    return g_host;
}

const char *nbtcc_error(void)
{
    return g_err;
}

void nbtcc_release(void)
{
    g_host = NULL;
    g_err[0] = 0;
}
