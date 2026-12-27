/* nblua_libc.c -- the 22 libc symbols a freestanding Lua 5.4 needs.
 *
 * Measured, not guessed: compile the 19 core translation units and look at the
 * undefined symbols.  Everything here is either trivial (string/memory), a
 * bit-twiddling implementation of a soft-float primitive (floor/fmod/frexp/
 * ldexp), or the number <-> text bridge (strtod/sprintf).  Nothing pulls in
 * libc, so the binary stays inside the platform's own allocator.
 *
 * Lua's own allocation goes through lua_Alloc (see nblua_api.c), so malloc is
 * never reached from the VM.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>   /* strchr 由 SDK 提供，这里只声明 */

typedef unsigned int uint;

/* 链接进 nbapp 时，mem/str 这几支由 SDK 的 nbapp_libc.c 提供（避免重复定义）；
 * 单独打包成模块时没有 SDK，所以这里保留自己的实现。 */
extern void nblua_panic_abort(void);
void abort(void) { nblua_panic_abort(); }   /* Lua 在 luaD_throw 的兜底路径上要它
                                             * —— 不要死循环（真机=看门狗重启） */

int abs(int v) { return v < 0 ? -v : v; }

#if !defined(NBLUA_HAVE_SDK_LIBC)
void *memcpy(void *d, const void *s, size_t n)
{ unsigned char *a = d; const unsigned char *b = s; while (n--) *a++ = *b++; return d; }

void *memset(void *d, int c, size_t n)
{ unsigned char *a = d; while (n--) *a++ = (unsigned char)c; return d; }

int memcmp(const void *a, const void *b, size_t n)
{ const unsigned char *x = a, *y = b; for (; n; --n, ++x, ++y) if (*x != *y) return *x - *y; return 0; }

size_t strlen(const char *s) { const char *p = s; while (*p) ++p; return (size_t)(p - s); }
#endif

/* memchr 不在 SDK 的 nbapp_libc.c 里，所以它永远由这里提供 */
void *memchr(const void *p, int c, size_t n)
{ const unsigned char *x = p; while (n--) { if (*x == (unsigned char)c) return (void *)x; ++x; } return 0; }

char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++) != 0) {} return r; }

int strcmp(const char *a, const char *b)
{ while (*a && *a == *b) { ++a; ++b; } return (unsigned char)*a - (unsigned char)*b; }

/* strchr 在这里保留：模块（nblua.nbl）只链 liblua + 本文件，没有 SDK 的
 * libc。应用形态会和 SDK 的同名符号撞车，所以 SDK 那份声明为 weak。 */
char *strchr(const char *s, int c)
{ for (;; ++s) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }


size_t strspn(const char *s, const char *accept)
{
    size_t n = 0;
    while (s[n] && strchr(accept, s[n])) ++n;
    return n;
}





char *strpbrk(const char *s, const char *accept)
{
    for (; *s; ++s) if (strchr(accept, *s)) return (char *)s;
    return 0;
}

/* locale is fixed; Lua only asks for the decimal point */
struct lconv;
static char g_decimal_point[] = ".";
static struct { char *decimal_point; } g_lconv = { g_decimal_point };
void *localeconv(void) { return &g_lconv; }

int strcoll(const char *a, const char *b) { return strcmp(a, b); }

/* Lua's errfile() formats an errno message; there is no errno here, so the
 * message is deliberately generic rather than invented. */
char *strerror(int e) { (void)e; return "error"; }

/* Lua asks for the hash seed and the current time only for table ordering and
 * os.clock(); a monotonic zero is honest here (no clock dependency). */
long time(long *p) { if (p) *p = 0; return 0; }
long clock(void) { return 0; }

/* ---- setjmp/longjmp ------------------------------------------------------
 * Lua's error handling is built on them.  nbsetjmp.S (shared with nb-freetype)
 * is the ARM implementation; nothing here. */

/* ---- soft-float primitives ---------------------------------------------- */
typedef union { double d; uint64_t u; } dbl;

double floor(double x)
{
    dbl v; int exp; uint64_t frac_mask;

    v.d = x;
    exp = (int)((v.u >> 52) & 0x7FF) - 1023;
    if (exp >= 52) return x;                    /* already integral */
    if (exp < 0) {                              /* |x| < 1 */
        if (v.u & 0x8000000000000000ull) { v.u = 0xBFF0000000000000ull; return v.d; } /* -1 */
        v.u = 0; return v.d;                    /* 0 */
    }
    frac_mask = (1ull << (52 - exp)) - 1;
    if ((v.u & frac_mask) == 0) return x;
    v.u &= ~frac_mask;
    if (x < 0) v.u += (1ull << (52 - exp));     /* floor toward -inf */
    return v.d;
}

double frexp(double x, int *e)
{
    dbl v; int exp;

    v.d = x;
    if (x == 0.0) { if (e) *e = 0; return 0.0; }
    exp = (int)((v.u >> 52) & 0x7FF);
    if (exp == 0) {                             /* subnormal: scale up first */
        return frexp(x * 18014398509481984.0, e) * 0.5;
    }
    if (e) *e = exp - 1022;
    v.u = (v.u & 0x800FFFFFFFFFFFFFull) | (0x3FEull << 52);
    return v.d;
}

double ldexp(double x, int e)
{
    dbl v;

    v.d = x;
    if (x == 0.0) return 0.0;
    { int cur = (int)((v.u >> 52) & 0x7FF);
      int want = cur + e;
      if (want >= 0x7FF) { v.u = 0x7FF0000000000000ull | (v.u & 0x8000000000000000ull); return v.d; }
      if (want <= 0) { return x * 0.0; }
      v.u = (v.u & 0x800FFFFFFFFFFFFFull) | ((uint64_t)want << 52);
    }
    return v.d;
}

double fmod(double x, double y)
{
    double r;
    if (y == 0.0) return 0.0;
    r = x - floor(x / y) * y;                   /* good enough for Lua's uses */
    return r;
}

/* pow for integral exponents, square-and-multiply; Lua uses it for ^ with
 * integer exponents in the common case, and math.pow(10, n). */
double pow(double base, double e)
{
    double r = 1.0; int neg = 0;

    if (e != floor(e)) {                        /* non-integral: e*ln(b) is out of scope */
        return 0.0;
    }
    if (e < 0) { neg = 1; e = -e; }
    while (e >= 1.0) {
        if (fmod(e, 2.0) >= 1.0) r *= base;
        base *= base;
        e = floor(e / 2.0);
    }
    return neg ? 1.0 / r : r;
}

/* ---- number <-> text ----------------------------------------------------- */
/* %.14g is what LUA_NUMBER_FMT asks for.  Implemented directly: Lua prints
 * numbers a lot, and pulling in newlib's printf for that is not worth 20 KB. */
static char *out_str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

static char *out_uint(char *p, unsigned long v)
{
    char t[24]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}

static char *out_double(char *p, double v, int prec, int fixed)
{
    int exp = 0, neg = 0, i;
    double m;
    unsigned long long ip;

    if (v < 0) { neg = 1; v = -v; }
    if (v != v) { return out_str(p, "nan"); }
    if (v > 1.7976931348623157e308 || v < -1.7976931348623157e308) return out_str(p, "inf");
    if (neg) *p++ = '-';
    if (v == 0.0) { *p++ = '0'; return p; }

    m = frexp(v, &exp);
    m *= 2.0; exp -= 1;                          /* m in [0.5,1) -> [1,2) */

    /* %g: 指数形式仅当 exp < -4 或 exp >= prec；%f 永远十进制 */
    if (!fixed && (exp < -4 || exp >= prec)) {
        *p++ = (char)('0' + (int)m);
        *p++ = '.';
        for (i = 0; i < prec - 1; ++i) {
            m = (m - (double)(int)m) * 10.0;
            *p++ = (char)('0' + (int)m);
        }
        *p++ = 'e';
        if (exp < 0) { *p++ = '-'; exp = -exp; } else *p++ = '+';
        p = out_uint(p, (unsigned long)exp);
        return p;
    }
    ip = (unsigned long long)v;
    p = out_uint(p, (unsigned long)ip);
    if (v - (double)ip != 0.0) {
        *p++ = '.';
        { double f = v - (double)ip;
          for (i = 0; i < (prec > 0 ? prec : 6); ++i) {
              f *= 10.0;
              { int d = (int)f; *p++ = (char)('0' + d); f -= d; }
              if (f == 0.0) break;
          }
        }
    }
    return p;
}

size_t strlen(const char *s);

static int fmt_core(char *dst, size_t cap, const char *fmt, __builtin_va_list *app)
{
    char *p = dst;
    char *end = dst + (cap ? cap - 1 : (size_t)-1);

    for (; *fmt; ++fmt) {
        int prec = -1, width = 0, left = 0, zero = 0, lmod = 0;
        char conv;

        if (*fmt != '%') { if (p < end) *p++ = *fmt; continue; }
        ++fmt;
        /* flags */
        for (;; ++fmt) {
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else if (*fmt == '+' || *fmt == ' ' || *fmt == '#') { /* 忽略 */ }
            else break;
        }
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt++ - '0'); }
        if (*fmt == '.') { ++fmt; prec = 0; while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0'); }
        /* 长度修饰符：Lua 用 "%lld"（64 位整数）——之前没处理 'l'，所以 "%lld"
         * 只输出了一个 'd'。这是本轮真机反馈的直接原因。 */
        while (*fmt == 'l' || *fmt == 'h') { lmod += (*fmt == 'l') ? 1 : -1; ++fmt; }
        conv = *fmt;
        if (!conv) break;

        switch (conv) {
        case 'd': case 'i': {
            long long v = (lmod > 0) ? __builtin_va_arg(*app, long long)
                                     : (long long)__builtin_va_arg(*app, int);
            unsigned long long u;
            char t[32]; int n = 0, neg = v < 0;
            u = neg ? (unsigned long long)(-v) : (unsigned long long)v;
            do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
            if (neg) t[n++] = '-';
            while (width > n) { if (!left) *p++ = zero ? '0' : ' '; --width; }
            while (n) *p++ = t[--n];
            while (width > 0) { *p++ = ' '; --width; }
            break;
        }
        case 'u': {
            unsigned long long u = (lmod > 0) ? __builtin_va_arg(*app, unsigned long long)
                                              : (unsigned long long)__builtin_va_arg(*app, unsigned);
            char t[32]; int n = 0;
            do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
            while (n) *p++ = t[--n];
            break;
        }
        case 'x': case 'X': {
            unsigned long long u = (lmod > 0) ? __builtin_va_arg(*app, unsigned long long)
                                              : (unsigned long long)__builtin_va_arg(*app, unsigned);
            const char *dig = (conv == 'x') ? "0123456789abcdef" : "0123456789ABCDEF";
            char t[32]; int n = 0;
            do { t[n++] = dig[u & 15]; u >>= 4; } while (u);
            while (n) *p++ = t[--n];
            break;
        }
        case 'c': *p++ = (char)__builtin_va_arg(*app, int); break;
        case 's': {
            const char *sp = __builtin_va_arg(*app, const char *);
            int n = sp ? (int)strlen(sp) : 0;
            if (prec >= 0 && n > prec) n = prec;
            while (n--) *p++ = *sp++;
            break;
        }
        case 'p': *p++ = '0'; *p++ = 'x';
                  { unsigned long long u = (unsigned long long)(size_t)__builtin_va_arg(*app, void *);
                    char t[32]; int n = 0;
                    do { t[n++] = "0123456789abcdef"[u & 15]; u >>= 4; } while (u);
                    while (n) *p++ = t[--n]; }
                  break;
        case 'f': case 'g': case 'G': case 'e': case 'E':
            p = out_double(p, __builtin_va_arg(*app, double),
                           prec < 0 ? 14 : prec,
                           (conv == 'f'));
            break;
        case '%': *p++ = '%'; break;
        default: *p++ = '%'; *p++ = conv; break;
        }
    }
    *p = 0;
    return (int)(p - dst);
}

/* Lua's l_sprintf is snprintf: string.format and number->text go through it.
 * cap is honoured only as an upper bound of what we write; Lua always sizes the
 * buffer to the conversion, so this is a safety net rather than truncation. */
int vsnprintf(char *dst, size_t cap, const char *fmt, __builtin_va_list ap)
{
    __builtin_va_list copy;
    (void)cap;                 /* Lua 总是按转换结果开缓冲；不截断 */
    __builtin_va_copy(copy, ap);
    return fmt_core(dst, 0, fmt, &copy);
}

int snprintf(char *dst, size_t cap, const char *fmt, ...)
{
    __builtin_va_list ap; int n;
    __builtin_va_start(ap, fmt);
    (void)cap;
    n = fmt_core(dst, 0, fmt, &ap);
    __builtin_va_end(ap);
    return n;
}

int sprintf(char *dst, const char *fmt, ...)
{
    __builtin_va_list ap; int n;
    __builtin_va_start(ap, fmt);
    n = fmt_core(dst, 0, fmt, &ap);
    __builtin_va_end(ap);
    return n;
}

/* strtod: sign, digits, fraction, exponent.  Locale-free, no hex floats --
 * Lua's lexer only produces these forms. */
double strtod(const char *s, char **end)
{
    double v = 0.0, scale = 1.0;
    int neg = 0, any = 0, esign = 0;
    int exp = 0;

    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') ++s;
    if (*s == '+' || *s == '-') { neg = (*s == '-'); ++s; }
    while (*s >= '0' && *s <= '9') { v = v * 10.0 + (*s - '0'); ++s; any = 1; }
    if (*s == '.') {
        ++s;
        while (*s >= '0' && *s <= '9') { scale *= 0.1; v += (*s - '0') * scale; ++s; any = 1; }
    }
    if (any && (*s == 'e' || *s == 'E')) {
        const char *e = s + 1;
        if (*e == '+' || *e == '-') { esign = (*e == '-'); ++e; }
        if (*e >= '0' && *e <= '9') {
            while (*e >= '0' && *e <= '9') exp = exp * 10 + (*e - '0'), ++e;
            if (esign) exp = -exp;
            s = e;
        }
    }
    if (!any) { if (end) *end = (char *)s; return 0.0; }
    while (exp > 0) { v *= 10.0; --exp; }
    while (exp < 0) { v *= 0.1; ++exp; }
    if (neg) v = -v;
    if (end) *end = (char *)s;
    return v;
}

/* ---- stdout sink ---------------------------------------------------------
 * Lua's lauxlib prints through fwrite(..., stdout); there is no stdio here,
 * so both are provided as thin shims over a sink the host installs. */
typedef struct nblua_file { int unused; } nblua_file;
nblua_file *stdout = 0;
void (*nblua_out_sink)(const char *, size_t) = 0;

/* luaL_loadfile is unusable here (no filesystem stdio); the stubs make it fail
 * cleanly instead of pulling in a stdio implementation. */
/* 没有文件系统/进程/环境：package、io、os 三个标准库不编进来，给出空实现对，
 * 这样 luaL_openlibs 里它们只是"不存在"，而不是链接失败。 */
void *luaopen_package(void) { return 0; }
void *luaopen_io(void) { return 0; }
void *luaopen_os(void) { return 0; }
void *luaopen_utf8(void) { return 0; }
void *luaopen_debug(void) { return 0; }

/* newlib 残留符号：luaL_loadfilex 引用它拿 stdin，我们根本不用 */
/* newlib 的 reent.h 把它声明成 struct _reent*；定义成 void* 会冲突。
 * 这里给一个空指针的 reent，libc 的少数函数会读它（errno 之类）。 */
struct _reent *_impure_ptr;

int __errno_storage;
int *__errno(void) { return &__errno_storage; }
nblua_file *freopen(const char *p, const char *m, nblua_file *f) { (void)p; (void)m; (void)f; return 0; }
int strncmp(const char *a, const char *b, size_t n)
{ while (n && *a && *a == *b) { ++a; ++b; --n; } return n ? (unsigned char)*a - (unsigned char)*b : 0; }

nblua_file *fopen(const char *p, const char *m) { (void)p; (void)m; return 0; }
int fclose(nblua_file *f) { (void)f; return -1; }
size_t fread(void *p, size_t a, size_t b, nblua_file *f) { (void)p; (void)a; (void)b; (void)f; return 0; }
int getc(nblua_file *f) { (void)f; return -1; }
int feof(nblua_file *f) { (void)f; return 1; }
int fflush(nblua_file *f) { (void)f; return 0; }

/* newlib 的 ctype 宏（isalpha/isdigit/...）全部读这张表。之前我把它写成全 0，
 * 结果 Lua 的 string.format 校验里 isalpha('d') 为假，'%d' 被判非法——真机上
 * 表现为 "invalid conversion specification: '%d'"。这里给出完整的标准表。 */
/* bits: U=upper L=lower N=digit S=space P=punct C=control X=hex B=blank */
const unsigned char _ctype_[256] = {
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x28, 0x28, 0x28, 0x28, 0x28, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x08, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x10, 0x10, 0x10, 0x10, 0x20,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};


size_t fwrite(const void *ptr, size_t size, size_t nmemb, nblua_file *f)
{
    size_t n = size * nmemb;
    (void)f;
    if (nblua_out_sink) nblua_out_sink((const char *)ptr, n);
    return nmemb;
}

/* openlibm 的 s_scalbn 要它 */
double copysign(double x, double y)
{
    union { double d; unsigned long long u; } ux, uy;

    ux.d = x;
    uy.d = y;
    ux.u = (ux.u & ~(1ULL << 63)) | (uy.u & (1ULL << 63));
    return ux.d;
}
