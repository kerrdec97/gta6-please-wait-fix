/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 kerrdec97
 */
/* Pure text edit of the "attributePub" number in a PS5 param.json. No console calls, so it is unit-tested on a PC. */
#pragma once
#include <stddef.h>

enum {
    ATTRPUB_CHANGED = 0,       /* *out holds the new text */
    ATTRPUB_ALREADY = 1,       /* value is already the wanted one; *out is NULL */
    ATTRPUB_ERR_NO_KEY = -1,   /* no "attributePub" key */
    ATTRPUB_ERR_DUP_KEY = -2,  /* more than one "attributePub" key */
    ATTRPUB_ERR_VALUE = -3,    /* key is not followed by : <plain non-negative integer> */
    ATTRPUB_ERR_NOMEM = -4,
    ATTRPUB_ERR_BINARY = -5    /* a NUL byte inside the text: not a plain JSON file */
};

/* in/in_len: file bytes (no terminator needed). want: 0..999. old_value receives the number found (or -1).
   On ATTRPUB_CHANGED the caller frees *out. Every byte outside the number is kept as it was. */
int attrpub_edit(const char *in, size_t in_len, int want, char **out, size_t *out_len, int *old_value);
