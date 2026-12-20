# Makefile -- build TCC as a loadable module (nbtcc.nbl).
#
#   make          -> build/nbtcc.nbl
#   make size     -> section sizes
#   make clean
#
# The module is called by index; entry order is the ABI and is checked
# against ../../toolchain/abi/nbtcc.json at build time.

MODULE   := nbtcc
SDK      ?= ../../toolchain
ARMCC    := $(SDK)/armtc-tools/arm-none-eabi-gcc
ARMAS    := $(SDK)/armtc-tools/arm-none-eabi-as
OBJCOPY  := $(SDK)/armtc-tools/arm-none-eabi-objcopy
PYTHON   ?= python3

OUT      := build
ELF      := $(OUT)/$(MODULE).elf
NSO      := $(OUT)/$(MODULE).nbl
LDSCRIPT := $(SDK)/templates/module.ld

TCCSRC   := src
ARCH     := -mcpu=arm926ej-s -marm -mfloat-abi=soft
NEWLIB   := -isystem $(SDK)/armtc/root/usr/include/newlib
TCCDEF   := -DTCC_TARGET_ARM -DCONFIG_TCC_STATIC -DTCC_ARM_EABI -DTCC_ARM_SOFT_FLOAT -DHP_PRIME
INCS     := -I$(SDK)/sdk/include/tcc -I$(SDK)/sdk/include/tcc/sys -I$(SDK)/sdk/include -I. -I$(TCCSRC)

# tcc.o must stay -O0: at -O1/-O2 TCC reports "struct/union/enum already
# defined" during predefines.
TCC_CFLAGS := $(ARCH) -O0 -std=gnu99 -ffreestanding -fno-pic -fno-builtin \
              -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
              -ffunction-sections -fdata-sections -w \
              $(INCS) $(TCCDEF) $(NEWLIB) -include $(TCCSRC)/config.h

CFLAGS   := $(ARCH) -Os -std=gnu99 -ffreestanding -fno-pic -fno-builtin \
            -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
            -ffunction-sections -fdata-sections -w \
            $(INCS) $(TCCDEF) $(NEWLIB)

ENTRIES  := nbtcc_version nbtcc_set_host nbtcc_compile nbtcc_error nbtcc_release
UNDEFS   := $(foreach e,$(ENTRIES),-Wl,--undefined=$(e))

OBJS     := $(OUT)/tcc.o $(OUT)/nbtcc_api.o $(OUT)/nbtcc_libc.o \
            $(OUT)/hp_libc.o $(OUT)/hp_vsnprintf.o $(OUT)/nbtcc_svc.o

all: $(NSO)

$(OUT):
	@mkdir -p $@

# tccpp.c #includes "tccdefs_.h" as C string literals.  Upstream generates it
# with a host helper that is not in the vendored tree; tccdefs.py is the same
# transformation.
$(TCCSRC)/tccdefs_.h: $(TCCSRC)/include/tccdefs.h tccdefs.py
	$(PYTHON) tccdefs.py $< $@

$(OUT)/tcc.o: $(TCCSRC)/tcc.c $(TCCSRC)/tccdefs_.h | $(OUT)
	$(ARMCC) $(TCC_CFLAGS) -c $< -o $@

$(OUT)/nbtcc_api.o: nbtcc_api.c nbtcc.h | $(OUT)
	$(ARMCC) $(CFLAGS) -c $< -o $@

$(OUT)/nbtcc_libc.o: nbtcc_libc.c nbtcc.h | $(OUT)
	$(ARMCC) $(CFLAGS) -c $< -o $@

# hp_libc provides the firmware-heap allocator; weaken those four symbols so
# the module's arena-backed ones (nbtcc_libc.c) win the link.
$(OUT)/hp_libc.o: $(SDK)/sdk/src/hp_libc.c | $(OUT)
	$(ARMCC) $(CFLAGS) -c $< -o $@
	$(OBJCOPY) --weaken-symbol=malloc --weaken-symbol=free \
	           --weaken-symbol=realloc --weaken-symbol=calloc --weaken-symbol=exit --weaken-symbol=abort $@

$(OUT)/hp_vsnprintf.o: $(SDK)/sdk/src/hp_vsnprintf.c | $(OUT)
	$(ARMCC) $(CFLAGS) -c $< -o $@

$(OUT)/nbtcc_svc.o: nbtcc_svc.S | $(OUT)
	$(ARMCC) $(ARCH) -c $< -o $@

$(ELF): $(OBJS) $(LDSCRIPT)
	$(ARMCC) $(ARCH) -nostdlib -nostartfiles -Wl,--emit-relocs -Wl,--gc-sections \
	    -Wl,-e,$(firstword $(ENTRIES)) -Wl,-T,$(LDSCRIPT) $(UNDEFS) \
	    -o $@ $(OBJS) -lgcc

$(NSO): $(ELF) $(SDK)/tools/nblpack.py
	$(PYTHON) $(SDK)/tools/nblpack.py $(ELF) $@ --version 0x10000 \
	    --entries $(subst $(space),$(comma),$(strip $(ENTRIES))) \
	    --abi-ledger $(SDK)/abi

size: $(ELF)
	$(SDK)/armtc-tools/arm-none-eabi-size -A $(ELF)

clean:
	rm -rf $(OUT)

comma := ,
space := $(subst ,, )
