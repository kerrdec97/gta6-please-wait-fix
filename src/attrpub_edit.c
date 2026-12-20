/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 kerrdec97
 */
#include "attrpub_edit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char KEY[] = "\"attributePub\"";
#define KEY_LEN (sizeof(KEY) - 1)

static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

int attrpub_edit(const char *in, size_t in_len, int want, char **out, size_t *out_len, int *old_value) {
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    if (old_value) *old_value = -1;
    if (!in || !out || !out_len || want < 0 || want > 999) return ATTRPUB_ERR_VALUE;
    if (memchr(in, 0, in_len)) return ATTRPUB_ERR_BINARY;

    size_t key_at = 0;
    int hits = 0;
    for (size_t i = 0; i + KEY_LEN <= in_len; i++) {
        if (in[i] == '"' && memcmp(in + i, KEY, KEY_LEN) == 0) {
            if (hits == 0) key_at = i;
            hits++;
            i += KEY_LEN - 1;
        }
    }
    if (hits == 0) return ATTRPUB_ERR_NO_KEY;
    if (hits > 1) return ATTRPUB_ERR_DUP_KEY;

    size_t p = key_at + KEY_LEN;
    while (p < in_len && is_ws(in[p])) p++;
    if (p >= in_len || in[p] != ':') return ATTRPUB_ERR_VALUE;
    p++;
    while (p < in_len && is_ws(in[p])) p++;
    size_t num_at = p;
    long value = 0;
    while (p < in_len && in[p] >= '0' && in[p] <= '9') {
        value = value * 10 + (in[p] - '0');
        if (value > 0x7fffffffL) return ATTRPUB_ERR_VALUE;
        p++;
    }
    size_t num_len = p - num_at;
    if (num_len == 0) return ATTRPUB_ERR_VALUE;
    /* the number must end the value: next non-space byte is , or } */
    size_t q = p;
    while (q < in_len && is_ws(in[q])) q++;
    if (q >= in_len || (in[q] != ',' && in[q] != '}')) return ATTRPUB_ERR_VALUE;

    if (old_value) *old_value = (int)value;
    if (value == want) return ATTRPUB_ALREADY;

    char num[8];
    int new_len = snprintf(num, sizeof(num), "%d", want);
    size_t total = in_len - num_len + (size_t)new_len;
    char *buf = malloc(total + 1);
    if (!buf) return ATTRPUB_ERR_NOMEM;
    memcpy(buf, in, num_at);
    memcpy(buf + num_at, num, (size_t)new_len);
    memcpy(buf + num_at + new_len, in + p, in_len - p);
    buf[total] = 0;
    *out = buf;
    *out_len = total;
    return ATTRPUB_CHANGED;
}
