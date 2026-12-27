/* tccdemo -- load the TCC module, compile a C program, then LOAD AND RUN it.
 *
 * The compile half uses the nbtcc module's stable API; the run half uses the
 * ELF loader in elfrun.c plus the runtime objects from the tcc-rt resource
 * (rt_core.o / rt_svc.o / rt_aeabi.o / rt_math.o, the same files prime-tcc's
 * on-device TCC links).  The program's printf output goes to the runtime's
 * PRIMELOG ring inside the loaded image; we read it back and show it.
 */
#include <nbapp.h>
#include <nbapp_diag.h>
#include "nbtcc.h"
#include "elfrun.h"

#ifndef LOOPS
#define LOOPS 1
#endif

static void *host_alloc(unsigned n) { return nb_alloc((uint32_t)n); }
static void host_free(void *p) { nb_free(p); }
static unsigned host_alloc_size(void *p) { return (unsigned)nb_alloc_size(p); }

static void *host_realloc(void *p, unsigned n)
{
    unsigned old, i;
    unsigned char *q;
    if (!p) return nb_alloc(n);
    old = nb_alloc_size(p);
    if (n <= old) return p;
    q = (unsigned char *)nb_alloc(n);
    if (!q) return 0;
    for (i = 0; i < old; ++i) q[i] = ((unsigned char *)p)[i];
    nb_free(p);
    return q;
}

static const nbtcc_host g_host = {
    NBTCC_HOST_ABI, host_alloc, host_free, host_realloc, host_alloc_size, 0
};

static const char g_src[] =
    "int printf(const char *fmt, ...);\n"
    "int main(void) {\n"
    "    int i, s = 0;\n"
    "    for (i = 1; i <= 10; ++i) s += i;\n"
    "    printf(\"hello from TCC, sum=%d\\n\", s);\n"
    "    return s;\n"
    "}\n";

static const char g_add[] =
    "int add(int a, int b) { return a + b; }\n";

static const char g_bad[] = "int broken( { return ;\n";

static void mark(const char *name, const char *text)
{
    char path[64];
    int i = 0, j = 0;
    void *f;
    while (name[i]) { path[j++] = name[i++]; }
    path[j] = 0;
    f = nb_open(path, "w");
    if (f) { nb_write(f, text, (int)text[0] ? 1 : 0); nb_close(f); }
}

static void out_line(void *f, const char *s)
{
    int n = 0;
    while (s[n]) ++n;
    nb_write(f, s, n);
}

static void out_num(void *f, const char *k, unsigned v)
{
    char b[16];
    int i = 0;
    out_line(f, k);
    out_line(f, "=");
    if (!v) b[i++] = '0';
    while (v) { b[i++] = (char)('0' + v % 10); v /= 10; }
    while (i) nb_write(f, &b[--i], 1);
    out_line(f, "\n");
}

static void mkpath(char *out, const char *name)
{
    const char *d = nb_app_dir();
    int i = 0, j;
    for (j = 0; d[j] && i < 100; ++j) out[i++] = d[j];
    if (i && out[i - 1] != '\\') out[i++] = '\\';
    for (j = 0; name[j] && i < 126; ++j) out[i++] = name[j];
    out[i] = 0;
}

/* Read a whole file into an arena block. */
static unsigned char *slurp(const char *path, unsigned *size)
{
    void *f = nb_open(path, "rb");
    unsigned n;
    unsigned char *b;
    if (!f) return 0;
    n = (unsigned)nb_size(f);
    b = (unsigned char *)nb_alloc(n ? n : 1);
    if (!b) { nb_close(f); return 0; }
    if (n && nb_read(f, b, (int)n) != (int)n) { nb_free(b); nb_close(f); return 0; }
    nb_close(f);
    *size = n;
    return b;
}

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
    nb_lib lib, bad;
    unsigned (*ver)(void);
    int (*set_host)(const nbtcc_host *);
    int (*compile)(const char *, const char *, const char *,
                   const char *const *, int);
    const char *(*err)(void);
    int rc, rc1, rc2, rc_open, rcbad, rc_err, rc_rec, i, outsz = 0;
    int run_rc = -999, run2_rc = -999;
    unsigned u0, u1, peak, drift, fw_max;
    unsigned loop_used_min = ~0u, loop_used_max = 0, modbytes = 0;
    char out1[128], out2[128], out3[128], badf[128];
    char rtp[4][128];
    static const char *rtn[4] = { "rt_core.o", "rt_svc.o", "rt_aeabi.o", "rt_math.o" };
    const char *files[4];
    int have_rt = 1;
    char logbuf[512];
    unsigned logn = 0;

    mkpath(out1, "out.elf");
    mkpath(out2, "out2.elf");
    mkpath(out3, "out3.elf");
    mkpath(badf, "bad.elf");

    for (i = 0; i < 4; ++i) {
        if (!nb_res_path("tcc-rt", NBL_VER(1, 0), rtn[i], rtp[i], sizeof rtp[i]))
            have_rt = 0;
        files[i] = rtp[i];
    }

    nb_set_exit_code(11);                 /* 进了 nb_main */
    nb_cls(NB_WHITE);
    nb_text(6, 6, "nbtcc demo", NB_BLACK);
    nb_text(6, 24, "loading nbtcc.nbl ...", NB_GREY);

    mark("m0", "s");
    rc = nb_lib_open_req(&lib, "nbtcc.nbl", NBL_VER(1, 0));
    rc_open = rc;
    mark("m1", "s");
    if (rc != NB_LIB_OK) {
        nb_printf_at(6, 42, NB_RED, "module open failed: %d", rc);
        nb_set_exit_code(90 + (rc < 0 ? -rc : rc));
        stay(8000);
        return;
    }
    nb_set_exit_code(12);                 /* 模块打开成功 */

    ver = nb_lib_entry(&lib, 0);
    set_host = nb_lib_entry(&lib, 1);
    compile = nb_lib_entry(&lib, 2);
    err = nb_lib_entry(&lib, 3);
    if (!ver || !set_host || !compile || !err) { nb_set_exit_code(98); stay(8000); return; }
    set_host(&g_host);

    u0 = nb_heap_used();
    /* compile + link the program against the runtime objects */
    rc1 = compile(g_src, out1,
                  "-nostdlib -shared -Wl,-e,hp_entry", files, have_rt ? 4 : 0);
    u1 = nb_heap_used();
    if (rc1 == 0) nb_set_exit_code(13);    /* 编译成功 */
    peak = nb_heap_peak();
    fw_max = nb_fw_live();

    for (i = 0; i < LOOPS; ++i) {
        unsigned used;
        rc2 = compile(g_add, out2, "-nostdlib -shared -Wl,-e,add", 0, 0);
        used = nb_heap_used();
        if (used < loop_used_min) loop_used_min = used;
        if (used > loop_used_max) loop_used_max = used;
        if (nb_fw_live() > fw_max) fw_max = nb_fw_live();
    }
    mark("m2", "s");
    drift = loop_used_max - loop_used_min;

    rc_err = compile(g_bad, badf, "-nostdlib -shared -Wl,-e,add", 0, 0);
    rc_rec = compile(g_add, out3, "-nostdlib -shared -Wl,-e,add", 0, 0);

    /* ---- run the produced binary ---- */
    if (rc1 == 0 && have_rt) {
        unsigned fsz = 0;
        unsigned char *img = slurp(out1, &fsz);
        if (img) {
            unsigned char *mem = 0;
            unsigned memsz = 0, entry = 0;
            int lr = nb_elf_load(img, fsz, &mem, &memsz, &entry);
            nb_free(img);
            if (lr == 0) {
                int (*fn)(unsigned, unsigned) = (int (*)(unsigned, unsigned))entry;
                nb_set_exit_code(14);      /* ELF 装载成功 */
                run_rc = fn(0, 0);
                nb_set_exit_code(15);      /* ELF 跑完 */
                {
                    const unsigned char *data = 0;
                    unsigned count = 0, ring = 0;
                    if (nb_elf_find_log(mem, memsz, &data, &count, &ring))
                        logn = nb_elf_read_log(data, 32768, count, logbuf, sizeof logbuf);
                }
                nb_free(mem);
            } else {
                run_rc = -1000 + lr;
            }
        }
    }

    /* the plain no-runtime binary: call its entry directly with (2, 3) */
    if (rc2 == 0) {
        unsigned fsz = 0;
        unsigned char *img = slurp(out2, &fsz);
        if (img) {
            unsigned char *mem = 0;
            unsigned memsz = 0, entry = 0;
            int lr = nb_elf_load(img, fsz, &mem, &memsz, &entry);
            nb_free(img);
            if (lr == 0) {
                int (*fn)(int, int) = (int (*)(int, int))entry;
                run2_rc = fn(2, 3);
                nb_free(mem);
            } else {
                run2_rc = -1000 + lr;
            }
        }
    }

    modbytes = (unsigned)lib.size;
    rcbad = nb_lib_open_req(&bad, "nbtcc_bad.nbl", NBL_VER(1, 0));
    if (rcbad == NB_LIB_OK) nb_lib_close(&bad);

    {
        void *rf = nb_open("result.txt", "w");
        if (rf) {
            out_num(rf, "open_rc", (unsigned)rc_open);
            out_num(rf, "abi_major", NBL_VER_MAJOR(ver()));
            out_num(rf, "abi_minor", NBL_VER_MINOR(ver()));
            out_num(rf, "bad_version_rc", (unsigned)(rcbad < 0 ? -rcbad : rcbad));
            out_num(rf, "compile1_rc", (unsigned)(rc1 < 0 ? -rc1 : rc1));
            out_num(rf, "compile2_rc", (unsigned)(rc2 < 0 ? -rc2 : rc2));
            out_num(rf, "error_path_rc", (unsigned)(rc_err < 0 ? -rc_err : rc_err));
            out_num(rf, "recovery_rc", (unsigned)(rc_rec < 0 ? -rc_rec : rc_rec));
            out_line(rf, "error_text=");
            out_line(rf, err());
            out_line(rf, "\n");
            out_num(rf, "runtime_files", (unsigned)(have_rt ? 4 : 0));
            out_num(rf, "run_rc", (unsigned)(run_rc < 0 ? -run_rc : run_rc));
            out_num(rf, "run2_rc", (unsigned)(run2_rc < 0 ? -run2_rc : run2_rc));
            out_line(rf, "program_output=");
            out_line(rf, logbuf);
            out_num(rf, "loops", (unsigned)LOOPS);
            out_num(rf, "arena_before", u0);
            out_num(rf, "arena_after", u1);
            out_num(rf, "arena_peak", peak);
            out_num(rf, "drift", drift);
            out_num(rf, "fw_live_max", fw_max);
            out_num(rf, "fallbacks", nb_alloc_fallbacks());
            out_num(rf, "module_bytes", (unsigned)lib.size);
            nb_close(rf);
        }
    }

    nb_lib_close(&lib);
    {
        void *rf2 = nb_open("result2.txt", "w");
        if (rf2) {
            out_num(rf2, "leak_after_close", nb_leak_bytes());
            out_num(rf2, "heap_used_after_close", nb_heap_used());
            out_num(rf2, "heap_peak", nb_heap_peak());
            out_num(rf2, "fallbacks", nb_alloc_fallbacks());
            nb_close(rf2);
        }
    }
    mark("m3", "s");

    nb_printf_at(6, 42, NB_BLACK, "abi %u.%u  module %u B",
                 NBL_VER_MAJOR(ver()), NBL_VER_MINOR(ver()), modbytes);
    nb_printf_at(6, 62, rc1 ? NB_RED : NB_GREEN,
                 "compile %d   err %d   recover %d", rc1, rc_err, rc_rec);
    nb_printf_at(6, 82, NB_BLACK, "run main -> %d   add(2,3) -> %d",
                 run_rc, run2_rc);
    nb_printf_at(6, 102, NB_GREY, "arena peak %u  fallbacks %u",
                 peak, (unsigned)nb_alloc_fallbacks());
    {
        int y = 122, n = 0, col = 0;
        char line[48];
        for (n = 0; logn && logbuf[n] && y < 220; ++n) {
            if (logbuf[n] == '\n' || col >= 44) {
                line[col] = 0;
                nb_text(6, y, line, NB_BLUE);
                y += 16;
                col = 0;
                if (logbuf[n] == '\n') continue;
            }
            line[col++] = logbuf[n];
        }
        if (col) { line[col] = 0; nb_text(6, y, line, NB_BLUE); }
    }
    (void)outsz;
    nb_set_exit_code(0);                  /* 正常结束（泄漏检查仍会改成 199） */
    stay(4000);
}
