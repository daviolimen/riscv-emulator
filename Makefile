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
SUITES       ?= rv64ui
-include $(SUITES:%=$(RVTESTS_SRC)/isa/%/Makefrag)
# Only -p- (physical memory) tests; -v- need Sv39 (milestone 5) and newlib.
P_TESTS      := $(foreach s,$(SUITES),$($(s)_p_tests))

.PHONY: all debug test riscv-tests clean

all: $(BIN)

debug:
	@$(MAKE) --no-print-directory SAN=1

$(BIN): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

riscv-tests:
	@command -v $(RISCV_PREFIX)gcc >/dev/null || \
		{ echo "missing $(RISCV_PREFIX)gcc: sudo pacman -S riscv64-elf-gcc"; exit 1; }
	@test -f $(RVTESTS_SRC)/env/p/riscv_test.h || \
		{ echo "submodules missing: git submodule update --init --recursive"; exit 1; }
	@mkdir -p $(RVTESTS)
	@$(MAKE) --no-print-directory -C $(RVTESTS) -f $(RVTESTS_SRC)/isa/Makefile \
		src_dir=$(RVTESTS_SRC)/isa XLEN=64 RISCV_PREFIX=$(RISCV_PREFIX) $(P_TESTS:=.dump)

test: $(BIN) riscv-tests
	@scripts/run-tests.sh $(BIN) $(P_TESTS:%=$(RVTESTS)/%)

clean:
	rm -rf build

-include $(OBJS:.o=.d)
