# SPDX-License-Identifier: GPL-3.0-or-later
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
CC      := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
VERSION ?= 1.1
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

clean:
	rm -rf $(OUT)

.PHONY: all test clean
