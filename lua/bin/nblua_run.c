/* nblua_run -- Lua 作为**二进制**：一个应用，链接 liblua.a 跑脚本。
 *
 * 脚本来源：优先 C:\DATA\script.lua；没有就运行内置示例（保证首次运行有输出）。
 * 内存：Lua 的每一次分配都走 arena（nblua_open 的 allocator 表），预算 192 KB，
 *       超了 Lua 自己报 "not enough memory"，而不是把机器拖死。
 */
#include <nbapp.h>
#include "nblua.h"
size_t strlen(const char *);

extern void (*nblua_out_sink)(const char *, size_t);

static void *a_alloc(unsigned n) { return nb_alloc((uint32_t)n); }
static void a_free(void *p) { nb_free(p); }

static char g_script[4096];

static int load_script(void)
{
    void *f = nb_open("script.lua", "rb");
    int n;
    if (!f) return 0;
    n = nb_read(f, g_script, (int)sizeof g_script - 1);
    nb_close(f);
    if (n <= 0) return 0;
    g_script[n] = 0;
    return 1;
}

static const char *DEMO =
    "local t = {3, 1, 4, 1, 5, 9, 2, 6}\n"
    "table.sort(t)\n"
    "print('Lua ' .. _VERSION)\n"
    "print('sorted: ' .. table.concat(t, ','))\n"
    "local s = 0\n"
    "for i = 1, 100 do s = s + i end\n"
    "print('sum 1..100 = ' .. s)\n"
    "print(string.format('%d + %d = %d', 3, 4, 7))\n"
    "print(string.format('pi ~ %.4f', 3.14159265))\n"
    "print(string.format('%s / %5.1f / %x', 'str', 2.5, 255))\n";

void nb_main(void)
{
    nblua_mem mem;
    nblua *S;
    unsigned used = 0, peak = 0;
    int have_file, rc;

    nb_cls(NB_WHITE);
    nblua_out_sink = 0;                    /* 先不要输出，避免半行 */

    if (0) {   /* 隔离测试用，已通过，保留代码但关闭 */
        extern int sprintf(char *, const char *, ...);
        char t[64];
        extern int snprintf(char *, size_t, const char *, ...);
        extern int vsnprintf(char *, size_t, const char *, __builtin_va_list);
        char u[64];
        sprintf(t, "%d %s %x %.3f", 42, "ab", 255, 1.5);
        snprintf(u, sizeof u, "%d|%s|%x", 42, "ab", 255);
        { int n = (int)strlen(t); t[n] = ' '; t[n+1] = 0;
          { int m = (int)strlen(u); int i; for (i = 0; i <= m; ++i) t[n + 1 + i] = u[i]; } }
        nb_text(120, 6, t, NB_RED);
        { void *df = nb_open("fmt.txt", "wb"); if (df) { nb_write(df, t, (int)strlen(t)); nb_close(df); } }
    }
    have_file = load_script();
    nb_printf_at(6, 6, NB_GREY, "nblua  script: %s", have_file ? "C:\\DATA\\script.lua" : "built-in demo");

    mem.alloc = a_alloc; mem.free = a_free; mem.realloc = 0;
    S = nblua_open(&mem, 192u * 1024u);
    if (!S) {
        nb_text(6, 30, "nblua_open failed", NB_RED);
        nb_delay(6000);
        return;
    }

    /* print 的输出去抓取到屏幕 + out.txt */
    {
        extern void nblua_screen_sink(const char *s, size_t n);
        extern void nblua_sink_open(void);
        extern void nblua_sink_close(void);
        nblua_out_sink = nblua_screen_sink;
        nblua_sink_open();
    }

    rc = nblua_run(S, have_file ? g_script : DEMO, "=script");
    if (rc) nb_printf_at(6, 200, NB_RED, "error %d: %s", rc, nblua_last_error(S));
    {   /* 诊断落盘：状态码与错误串 */
        void *rf = nb_open("res.txt", "wb");
        if (rf) {
            char b[160]; int o = 0;
            const char *msg = nblua_last_error(S);
            const char *pfx = "rc=";
            while (*pfx) b[o++] = *pfx++;
            b[o++] = (char)('0' + (rc > 9 ? 9 : rc));
            b[o++] = '\n';
            while (msg && *msg && o < (int)sizeof b - 1) b[o++] = *msg++;
            nb_write(rf, b, o);
            nb_close(rf);
        }
    }
    nblua_stats(S, &used, &peak);
    nb_printf_at(6, 216, NB_GREY, "lua heap %u B (peak %u), status %d", used, peak, rc);
    { extern void nblua_sink_close(void); nblua_sink_close(); }
    nb_delay(9000);
    nblua_close(S);
}
