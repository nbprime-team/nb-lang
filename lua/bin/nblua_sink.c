/* 把 Lua 的 print 送到屏幕：nb_print 逐行下移，自动换屏 */
#include <nbapp.h>
#include <stddef.h>

static char line[100];
static int len;
static int y = 34;
static void *g_out;                       /* 输出同时写进 out.txt */

void nblua_sink_open(void) { g_out = nb_open("out.txt", "wb"); }
void nblua_sink_close(void) { if (g_out) { nb_close(g_out); g_out = 0; } }

void nblua_screen_sink(const char *s, size_t n)
{
    size_t i;
    for (i = 0; i < n; ++i) {
        if (s[i] == '\n' || len >= (int)sizeof line - 1) {
            line[len] = 0;
            nb_text(6, y, line, NB_BLACK);
            if (g_out) { nb_write(g_out, line, len); nb_write(g_out, "\n", 1); }
            y += 18;
            len = 0;
        } else {
            line[len++] = s[i];
        }
    }
}
