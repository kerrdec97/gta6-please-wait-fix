/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 kerrdec97
 */
/* PC test stand-in for the PS5 payload SDK header. TEST_FW sets the firmware the stub reports. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>

#ifndef TEST_FW
#define TEST_FW 0x09600000u
#endif

static inline uint32_t kernel_get_fw_version(void) { return TEST_FW; }
static inline int32_t kernel_set_ucred_uid(pid_t p, uid_t u) { (void)p; (void)u; return 0; }
static inline int32_t kernel_set_ucred_ruid(pid_t p, uid_t u) { (void)p; (void)u; return 0; }
static inline int32_t kernel_set_ucred_caps(pid_t p, const uint8_t c[16]) { (void)p; (void)c; return 0; }
static inline int32_t kernel_get_ucred_attrs(pid_t p, uint8_t a[32]) { (void)p; (void)a; return 0; }
static inline int32_t kernel_set_ucred_attrs(pid_t p, const uint8_t a[32]) { (void)p; (void)a; return 0; }
