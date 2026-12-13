/* 在包含 Lua 头之前声明 sink，供 bin 应用把 print 接到底层输出 */
#ifndef NBLUA_STDOUT_H
#define NBLUA_STDOUT_H
#include <stddef.h>
extern void (*nblua_out_sink)(const char *, size_t);
#endif
