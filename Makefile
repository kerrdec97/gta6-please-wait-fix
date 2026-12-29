# SPDX-License-Identifier: GPL-3.0-or-later
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
CC      := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
VERSION ?= 1.2
# One pair of payloads (fix + restore) is built for each title ID listed here.
TITLES  ?= PPSA01547 PPSA38500
CFLAGS  := -O2 -Wall -Wextra -std=gnu11 -Isrc -I$(PS5_PAYLOAD_SDK)/target/include
LDFLAGS := -L$(PS5_PAYLOAD_SDK)/target/lib
LIBS    := -lkernel_sys
SRCS    := src/main.c src/attrpub_edit.c
OUT     ?= build
HOSTCC  ?= gcc

all: $(foreach t,$(TITLES),$(OUT)/$(t)-please-wait-fix.elf $(OUT)/$(t)-please-wait-fix-restore.elf)

$(OUT)/%-please-wait-fix.elf: $(SRCS) src/attrpub_edit.h
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DTITLE_ID=\"$*\" -DFIX_VERSION=\"$(VERSION)\" $(LDFLAGS) -o $@ $(SRCS) $(LIBS)

$(OUT)/%-please-wait-fix-restore.elf: $(SRCS) src/attrpub_edit.h
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DTITLE_ID=\"$*\" -DFIX_VERSION=\"$(VERSION)\" -DRESTORE $(LDFLAGS) -o $@ $(SRCS) $(LIBS)

# PC tests: no console and no SDK needed.
test:
	mkdir -p $(OUT)
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -Isrc \
	    -o $(OUT)/test_edit tests/test_edit.c src/attrpub_edit.c
	$(OUT)/test_edit tests/sample_param.json
	for t in $(TITLES); do TITLE=$$t sh tests/run_flow_test.sh || exit 1; done

# The SDK's start-up code stops silently on a firmware it does not know. SDK v0.50 does not know 14.23 and later.
OBJDUMP ?= llvm-objdump-18
check-elf: all
	for t in $(TITLES); do for k in fix fix-restore; do for v in 0x14230000 0x14400000 0x14420000; do \
	    $(OBJDUMP) -d $(OUT)/$$t-please-wait-$$k.elf | grep -q "\$$$$v" || \
	    { echo "$$t-please-wait-$$k.elf: the SDK used does not know firmware $$v"; exit 1; }; \
	done; done; done; echo "ELF CHECK: all passed"

clean:
	rm -rf $(OUT)

.PHONY: all test check-elf clean
