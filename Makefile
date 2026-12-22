# Emulator build. Sources: every src/*.c (layout is yours to change).
CFLAGS  := -std=c17 -Wall -Wextra -Werror -g -MMD -MP
LDFLAGS :=

# make SAN=1 (or make debug): sanitizers, separate build dir so objects never mix.
ifdef SAN
BUILD   := build/debug
CFLAGS  += -O0 -fno-omit-frame-pointer -fsanitize=address,undefined
LDFLAGS += -fsanitize=address,undefined
else
BUILD   := build/release
CFLAGS  += -O2
endif

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)
BIN  := $(BUILD)/rvemu

# riscv-tests, built out of tree so the submodule stays clean.
RISCV_PREFIX ?= riscv64-elf-
RVTESTS_SRC  := $(abspath third_party/riscv-tests)
RVTESTS      := build/riscv-tests
SUITES       ?= rv64ui rv64um rv64ua rv64mi rv64si
-include $(SUITES:%=$(RVTESTS_SRC)/isa/%/Makefrag)
# -p-: physical memory only. -v-: the same tests run under Sv39; building them needs
# newlib headers (sudo pacman -S riscv64-elf-newlib), then run: make test V=1
TESTS        := $(foreach s,$(SUITES),$($(s)_p_tests) $(if $(V),$($(s)_v_tests)))

# Hand-written asm tests (tests/asm/X.s) -> raw binaries (build/asm/X.bin), no ELF loader needed.
# BIN_BASE must match the address where the emulator places the .bin in memory.
ASM_DIR   := tests/asm
ASM_BUILD := build/asm
BIN_BASE  ?= 0x0
ASM_BINS  := $(patsubst $(ASM_DIR)/%.s,$(ASM_BUILD)/%.bin,$(wildcard $(ASM_DIR)/*.s))

.PHONY: all debug test riscv-tests asm clean

all: $(BIN)

debug:
	@$(MAKE) --no-print-directory SAN=1

$(BIN): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD) $(ASM_BUILD):
	mkdir -p $@

asm: $(ASM_BINS)

# -march=rv64i: the toolchain default (rv64gc) silently emits 16-bit compressed instructions.
$(ASM_BUILD)/%.elf: $(ASM_DIR)/%.s | $(ASM_BUILD)
	$(RISCV_PREFIX)gcc -march=rv64i -mabi=lp64 -nostdlib -nostartfiles \
		-Wl,-Ttext=$(BIN_BASE) -Wl,-e,$(BIN_BASE) -Wl,--no-warn-rwx-segments -o $@ $<

# Keep the ELF and a disassembly next to the .bin, for objdump/gdb comparisons.
$(ASM_BUILD)/%.bin: $(ASM_BUILD)/%.elf
	$(RISCV_PREFIX)objcopy -O binary $< $@
	$(RISCV_PREFIX)objdump -d $< > $(ASM_BUILD)/$*.dump

.PRECIOUS: $(ASM_BUILD)/%.elf

riscv-tests:
	@command -v $(RISCV_PREFIX)gcc >/dev/null || \
		{ echo "missing $(RISCV_PREFIX)gcc: sudo pacman -S riscv64-elf-gcc"; exit 1; }
	@test -f $(RVTESTS_SRC)/env/p/riscv_test.h || \
		{ echo "submodules missing: git submodule update --init --recursive"; exit 1; }
	@mkdir -p $(RVTESTS)
	@$(MAKE) --no-print-directory -C $(RVTESTS) -f $(RVTESTS_SRC)/isa/Makefile \
		src_dir=$(RVTESTS_SRC)/isa XLEN=64 RISCV_PREFIX=$(RISCV_PREFIX) $(TESTS:=.dump)

test: $(BIN) riscv-tests
	@NM=$(RISCV_PREFIX)nm scripts/run-tests.sh $(BIN) $(TESTS:%=$(RVTESTS)/%)

clean:
	rm -rf build

-include $(OBJS:.o=.d)
