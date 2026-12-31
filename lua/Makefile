# nb-lang/lua -- 官方 Lua 5.4.7，两种形态：
#   build/liblua.a   静态库（链接进应用）
#   build/nblua.nbl  可装载模块（应用运行时打开）
#
# 没有 libc：port/nblua_libc.c 提供 Lua 需要的 22 个符号（实测得出，不是猜的），
# 内存全部走宿主的 allocator（nbapp 里就是 arena）。
SDK   ?= ../../toolchain
ARMCC := $(SDK)/armtc-tools/arm-none-eabi-gcc
AR    := $(SDK)/armtc-tools/arm-none-eabi-ar
PYTHON?= python3

ARCH  := -mcpu=arm926ej-s -marm -mfloat-abi=soft
CFLAGS:= $(ARCH) -Os -ffreestanding -fno-pic -fno-builtin -fno-stack-protector \
         -ffunction-sections -fdata-sections -I. -Iport -Isrc -Wno-unused-parameter -DLUA_INT_TYPE=LUA_INT_INT

CORE  := lapi lctype linit lcode ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes \
         lparser lstate lstring ltable ltm lundump lvm lzio lauxlib lbaselib \
         lcorolib lstrlib ltablib lmathlib
CORE_OBJ := $(addprefix build/obj/,$(CORE:=.o))
PORT_OBJ := build/obj/nblua_libc.o build/obj/nblua_api.o build/obj/nbsetjmp.o

# math 库要的 libm（sin/cos/log/exp/pow/sqrt…）：openlibm 的那几个源文件，
# 模块是 freestanding 的，没有 -lm 可链。
OLM      := $(SDK)/sdk/src/openlibm
OLM_SRCS := e_acos e_asin e_atan2 e_cosh e_exp e_log e_log10 e_rem_pio2 \
            e_sinh e_sqrt k_cos k_exp k_rem_pio2 k_sin k_tan s_atan s_ceil s_cos \
            s_expm1 s_fabs s_modf s_round s_scalbn s_sin s_tan s_tanh s_trunc
OLM_OBJ  := $(addprefix build/obj/,$(OLM_SRCS:=.o))
OBJ      := $(CORE_OBJ) $(PORT_OBJ) $(OLM_OBJ)

all: build/liblua.a build/nblua.nbl

build/obj/%.o: src/%.c | build/obj
	$(ARMCC) $(CFLAGS) -c -o $@ $<
build/obj/nblua_libc.o: port/nblua_libc.c | build/obj
	$(ARMCC) $(CFLAGS) -c -o $@ $<
build/obj/nblua_api.o: port/nblua_api.c nblua.h | build/obj
	$(ARMCC) $(CFLAGS) -c -o $@ $<
build/obj/%.o: $(OLM)/%.c | build/obj
	$(ARMCC) $(CFLAGS) -I$(OLM) -c -o $@ $<
build/obj/nbsetjmp.o: ../nbsetjmp.S | build/obj
	$(ARMCC) $(ARCH) -c -o $@ $<

# 静态库只含 Lua 核心：port 层（libc shim / 嵌入 API）由使用方编译，
# 这样链接进 nbapp 时可以打开 NBLUA_HAVE_SDK_LIBC 复用 SDK 的 mem/str 实现。
build/liblua.a: $(CORE_OBJ)
	$(AR) rcs $@ $^
	@echo "==> $@ (`stat -c%s $@` B)"

build/nblua.nbl: $(OBJ) nblua_pack.ld
	$(ARMCC) $(ARCH) -nostdlib -nostartfiles -Wl,--emit-relocs -Wl,--gc-sections \
	  -Wl,-e,nblua_open -Wl,-T,nblua_pack.ld \
	  -Wl,--undefined=nblua_open -Wl,--undefined=nblua_close \
	  -Wl,--undefined=nblua_run -Wl,--undefined=nblua_last_error \
	  -Wl,--undefined=nblua_stats -Wl,--undefined=nblua_set_output \
	  -Wl,--undefined=nblua_eval -Wl,--undefined=nblua_set_host \
	  -Wl,--undefined=nblua_runbuf \
	  -o build/nblua.elf $(OBJ) -lgcc
	$(PYTHON) $(SDK)/tools/nblpack.py build/nblua.elf $@ --version 0x10004 \
	    --format 2 --entries nblua_open,nblua_close,nblua_run,nblua_last_error,nblua_stats,nblua_set_output,nblua_eval,nblua_set_host,nblua_runbuf \
	    --abi-ledger ../../toolchain/abi

build/obj:
	mkdir -p $@

clean:
	rm -rf build
.PHONY: all clean
