APP     := nblua
ARENA   := 262144
LOG     := 0          # 1 会从原生应用里写文件：真机上可能阻塞，默认关
SDK     ?= ../../../toolchain
LDLIBS  := ../build/liblua.a -lgcc
SRCS    := nblua_run.c nblua_sink.c ../port/nblua_api.c ../port/nblua_libc.c
EXTRA_CFLAGS := -I.. -I../port -I../src -DNBLUA_HAVE_SDK_LIBC
include $(SDK)/templates/nbapp.mk
