# SPDX-License-Identifier: GPL-3.0-or-later
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
CC      := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
VERSION ?= 1.1
TITLE   ?= PPSA01547
CFLAGS  := -O2 -Wall -Wextra -std=gnu11 -Isrc -I$(PS5_PAYLOAD_SDK)/target/include \
           -DTITLE_ID=\"$(TITLE)\" -DFIX_VERSION=\"$(VERSION)\"
LDFLAGS := -L$(PS5_PAYLOAD_SDK)/target/lib
LIBS    := -lkernel_sys
SRCS    := src/main.c src/attrpub_edit.c
OUT     ?= build
HOSTCC  ?= gcc

all: $(OUT)/$(TITLE)-please-wait-fix.elf $(OUT)/$(TITLE)-please-wait-fix-restore.elf

$(OUT)/$(TITLE)-please-wait-fix.elf: $(SRCS) src/attrpub_edit.h
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) $(LIBS)

$(OUT)/$(TITLE)-please-wait-fix-restore.elf: $(SRCS) src/attrpub_edit.h
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DRESTORE $(LDFLAGS) -o $@ $(SRCS) $(LIBS)

# PC tests: no console and no SDK needed.
test:
	mkdir -p $(OUT)
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -Isrc \
	    -o $(OUT)/test_edit tests/test_edit.c src/attrpub_edit.c
	$(OUT)/test_edit tests/sample_param.json
	sh tests/run_flow_test.sh

clean:
	rm -rf $(OUT)

.PHONY: all test clean
