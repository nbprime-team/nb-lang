# tccdemo -- 装载 nbtcc.nbl 并调用它编译一段 C，打印耗时与内存
APP     := tccdemo
SDK     ?= ../../../toolchain
MODULES := ../build/nbtcc.nbl
ARENA   := 1572864
SRCS := tccdemo.c elfrun.c
EXTRA_CFLAGS := -I..
HOOK    := 1          # ESC/ON 能真的到达应用：退出不必等满超时
include $(SDK)/templates/nbapp.mk
