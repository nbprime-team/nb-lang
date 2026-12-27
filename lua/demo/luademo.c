/* luademo -- write a Lua script to a file, then run it through the nblua
 * module and show what the script printed.
 *
 * The module's print() goes through the host sink (nblua_set_output), so the
 * app sees exactly what a script prints.  The script is read back from the
 * file it was written to, so this is "produce a script and run it".
 */
#include <nbapp.h>
#include <nbapp_diag.h>
#include "nblua.h"

static void *h_alloc(unsigned n) { return nb_alloc((uint32_t)n); }
static void  h_free(void *p) { nb_free(p); }
static void *h_realloc(void *p, unsigned n)
{
    unsigned old, i;
    unsigned char *q;
    if (!p) return nb_alloc((uint32_t)n);
    old = nb_alloc_size(p);
    if (n <= old) return p;
    q = (unsigned char *)nb_alloc((uint32_t)n);
    if (!q) return 0;
    for (i = 0; i < old; ++i) q[i] = ((unsigned char *)p)[i];
    nb_free(p);
    return q;
}

/* script output sink: append to a fixed buffer */
static char g_out[512];
static unsigned g_out_n;
static void sink(const char *s, size_t n)
{
    unsigned i;
    for (i = 0; i < n && g_out_n + 1 < sizeof g_out; ++i)
        g_out[g_out_n++] = s[i];
    g_out[g_out_n] = 0;
}

static void w(void *f, const char *s) { int n = 0; while (s[n]) ++n; nb_write(f, s, n); }
static void wn(void *f, unsigned v)
{
    char b[16]; int i = 0;
    if (!v) b[i++] = '0';
    while (v) { b[i++] = (char)('0' + v % 10); v /= 10; }
    while (i) nb_write(f, &b[--i], 1);
}

static const char g_script[] =
    "local t = {}\n"
    "for i = 1, 5 do t[i] = i * i end\n"
    "print(\"hello from Lua\", table.concat(t, \",\"))\n"
    "local s = 0\n"
    "for i = 1, 100 do s = s + i end\n"
    "print(\"sum 1..100 =\", s)\n"
    "return s\n";

static const char g_bad[] = "return 1 +\n";

/* 显示停留：按 ESC/ON 立刻走；不按就等到超时。
 * 钩子装得上才收得到 ESC（无钩子的轮询路径拿不到按键）；退出时
 * nb_start 会还原槽并等两个连续静默采样，再决定是否释放映像。 */
static void stay(unsigned ms)
{
    unsigned t0 = nb_millis();
    nb_delay(40);                       /* 先吃掉启动那一下的按键状态 */
    (void)nb_key();
    while (nb_millis() - t0 < ms) {
        int k = nb_key();
        if (k != NB_KEY_NONE && NB_KEY_IS_EXIT(k)) break;
        nb_delay(50);
    }
}

void nb_main(void)
{
    nb_lib lib;
    nblua *(*op)(const nblua_mem *, unsigned);
    void (*cl)(nblua *);
    int (*run)(nblua *, const char *, const char *);
    const char *(*err)(nblua *);
    void (*stats)(nblua *, unsigned *, unsigned *);
    void (*setout)(void (*)(const char *, size_t));
    nblua_mem mem = { h_alloc, h_free, h_realloc };
    nblua *S;
    int rc = nb_lib_open_req(&lib, "nblua.nbl", NBL_VER(1, 0));
    void *f = nb_open("result.txt", "w");
    unsigned used = 0, peak = 0;
    int r1 = -1, r2 = -1;
    char src[512];
    unsigned srcn = 0;

    nb_set_exit_code(11);                 /* 进了 nb_main */
    nb_cls(NB_WHITE);
    nb_text(6, 6, "nblua demo", NB_BLACK);
    nb_text(6, 24, "loading nblua.nbl ...", NB_GREY);
    if (f) { w(f, "open_rc="); wn(f, (unsigned)(rc < 0 ? -rc : rc)); w(f, "\n"); }
    if (rc != NB_LIB_OK) {
        if (f) nb_close(f);
        nb_printf_at(6, 42, NB_RED, "module open failed: %d", rc);
        nb_set_exit_code(90 + (rc < 0 ? -rc : rc));
        stay(5000);
        return;
    }
    nb_set_exit_code(12);                 /* 模块打开成功 */

    op = nb_lib_entry(&lib, 0);
    cl = nb_lib_entry(&lib, 1);
    run = nb_lib_entry(&lib, 2);
    err = nb_lib_entry(&lib, 3);
    stats = nb_lib_entry(&lib, 4);
    setout = nb_lib_entry(&lib, 5);

    S = op ? op(&mem, 65536) : 0;
    if (S) nb_set_exit_code(13);          /* Lua state 建好 */
    if (f) { w(f, "state="); wn(f, S != 0); w(f, "\n"); }
    if (S) {
        void *sf;
        if (setout) setout(sink);
        /* produce the script file, then read it back and run it */
        sf = nb_open("hello.lua", "w");
        if (sf) { w(sf, g_script); nb_close(sf); }
        {
            void *rf = nb_open("hello.lua", "rb");
            if (rf) {
                int n = nb_read(rf, src, (int)sizeof src - 1);
                if (n > 0) srcn = (unsigned)n;
                src[srcn] = 0;
                nb_close(rf);
            }
        }
        if (f) { w(f, "script_bytes="); wn(f, srcn); w(f, "\n"); }
        if (srcn) { r1 = run(S, src, "=hello.lua"); if (r1 == 0) nb_set_exit_code(14); }
        r2 = run(S, g_bad, "=bad");
        if (f) {
            w(f, "run_rc="); wn(f, (unsigned)(r1 < 0 ? -r1 : r1)); w(f, "\n");
            w(f, "run_bad_rc="); wn(f, (unsigned)(r2 < 0 ? -r2 : r2)); w(f, "\n");
            w(f, "error="); w(f, err ? err(S) : "(none)"); w(f, "\n");
            w(f, "script_output="); w(f, g_out);
            w(f, "output_bytes="); wn(f, g_out_n); w(f, "\n");
        }
        if (stats) stats(S, &used, &peak);
        if (f) {
            w(f, "used="); wn(f, used); w(f, "\n");
            w(f, "peak="); wn(f, peak); w(f, "\n");
            w(f, "heap_used="); wn(f, nb_heap_used()); w(f, "\n");
            w(f, "fallbacks="); wn(f, nb_alloc_fallbacks()); w(f, "\n");
        }
        if (cl) cl(S);
        if (f) { w(f, "after_close="); wn(f, nb_heap_used()); w(f, "\n"); }
    }
    if (f) nb_close(f);
    nb_printf_at(6, 42, NB_BLACK, "module %u B  abi %u.%u",
                 (unsigned)lib.size, NBL_VER_MAJOR(lib.api_version),
                 NBL_VER_MINOR(lib.api_version));
    nb_printf_at(6, 62, (r1 == 0 && r2 != 0) ? NB_GREEN : NB_RED,
                 "run %d  bad %d  bytes %u", r1, r2, g_out_n);
    nb_printf_at(6, 82, NB_BLACK, "lua used %u  peak %u", used, peak);
    nb_printf_at(6, 102, NB_GREY, "fallbacks %u  heap %u",
                 (unsigned)nb_alloc_fallbacks(), nb_heap_used());
    {
        int y = 122, n = 0, col = 0;
        char line[48];
        for (n = 0; g_out[n] && y < 220; ++n) {
            if (g_out[n] == '\n' || col >= 44) {
                line[col] = 0;
                nb_text(6, y, line, NB_BLUE);
                y += 16;
                col = 0;
                if (g_out[n] == '\n') continue;
            }
            line[col++] = g_out[n];
        }
        if (col) { line[col] = 0; nb_text(6, y, line, NB_BLUE); }
    }
    nb_lib_close(&lib);
    nb_set_exit_code(0);                  /* 正常结束（泄漏检查仍会改成 199） */
    stay(4000);
}
