/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 kerrdec97
 */
/* PC unit test for attrpub_edit(). Usage: test_edit [param.json ...]
   Built-in cases always run; each file given is edited to 6 and checked byte for byte. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/attrpub_edit.h"

static int fails;

#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(const char *in, int want, int code, const char *out_text, int old) {
    char *out = NULL;
    size_t out_len = 0;
    int got_old = -2;
    int r = attrpub_edit(in, strlen(in), want, &out, &out_len, &got_old);
    CHECK(r == code, "code %d, expected %d for <%s>", r, code, in);
    if (code == ATTRPUB_CHANGED && r == ATTRPUB_CHANGED) {
        CHECK(out_len == strlen(out_text) && memcmp(out, out_text, out_len) == 0, "text <%.*s>, expected <%s>",
              (int)out_len, out, out_text);
    } else {
        CHECK(out == NULL, "output set on code %d", r);
    }
    if (old != -2) CHECK(got_old == old, "old %d, expected %d for <%s>", got_old, old, in);
    free(out);
}

static void file_case(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fails++; printf("FAIL cannot open %s\n", path); return; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *in = malloc((size_t)n + 1);
    if (fread(in, 1, (size_t)n, f) != (size_t)n) { fails++; printf("FAIL read %s\n", path); fclose(f); free(in); return; }
    fclose(f);
    char *out = NULL;
    size_t out_len = 0;
    int old = -1;
    int r = attrpub_edit(in, (size_t)n, 6, &out, &out_len, &old);
    if (r == ATTRPUB_ALREADY) {
        printf("ok   %s: already 6\n", path);
    } else if (r == ATTRPUB_CHANGED) {
        /* bytes that differ must all lie inside the number */
        size_t pre = 0;
        while (pre < (size_t)n && pre < out_len && in[pre] == out[pre]) pre++;
        size_t suf = 0;
        while (suf < (size_t)n - pre && suf < out_len - pre && in[n - 1 - suf] == out[out_len - 1 - suf]) suf++;
        size_t old_span = (size_t)n - pre - suf, new_span = out_len - pre - suf;
        CHECK(new_span == 1 && out[pre] == '6', "%s: new span %zu", path, new_span);
        CHECK(old_span >= 1 && old_span <= 3, "%s: old span %zu", path, old_span);
        for (size_t i = 0; i < old_span; i++) CHECK(in[pre + i] >= '0' && in[pre + i] <= '9', "%s: non-digit replaced", path);
        /* a second pass must report ALREADY */
        char *again = NULL;
        size_t again_len = 0;
        int old2 = -1;
        int r2 = attrpub_edit(out, out_len, 6, &again, &again_len, &old2);
        CHECK(r2 == ATTRPUB_ALREADY && old2 == 6, "%s: second pass code %d old %d", path, r2, old2);
        free(again);
        printf("ok   %s: %d -> 6, %ld -> %zu bytes, 1 number changed at offset %zu\n", path, old, n, out_len, pre);
    } else {
        fails++;
        printf("FAIL %s: code %d\n", path, r);
    }
    free(out);
    free(in);
}

int main(int argc, char **argv) {
    expect("{\"a\":1,\"attributePub\":4,\"b\":2}", 6, ATTRPUB_CHANGED, "{\"a\":1,\"attributePub\":6,\"b\":2}", 4);
    expect("{\"attributePub\": 4}", 6, ATTRPUB_CHANGED, "{\"attributePub\": 6}", 4);
    expect("{\r\n  \"attributePub\" :\t2\r\n}", 6, ATTRPUB_CHANGED, "{\r\n  \"attributePub\" :\t6\r\n}", 2);
    expect("{\"attributePub\":16,\"z\":0}", 6, ATTRPUB_CHANGED, "{\"attributePub\":6,\"z\":0}", 16);
    expect("{\"attributePub\":0}", 6, ATTRPUB_CHANGED, "{\"attributePub\":6}", 0);
    expect("{\"attributePub\":6,\"z\":0}", 6, ATTRPUB_ALREADY, NULL, 6);
    expect("{\"attribute\":4,\"attribute2\":4}", 6, ATTRPUB_ERR_NO_KEY, NULL, -1);
    expect("{\"attributePub2\":4}", 6, ATTRPUB_ERR_NO_KEY, NULL, -1);
    expect("{\"xattributePub\":4}", 6, ATTRPUB_ERR_NO_KEY, NULL, -1);
    expect("{\"attributePub\":4,\"x\":{\"attributePub\":4}}", 6, ATTRPUB_ERR_DUP_KEY, NULL, -1);
    expect("{\"attributePub\":\"4\"}", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\":-4}", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\":4.5}", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\":4", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\":", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\"", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\" 4}", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("{\"attributePub\":99999999999999999999}", 6, ATTRPUB_ERR_VALUE, NULL, -1);
    expect("", 6, ATTRPUB_ERR_NO_KEY, NULL, -1);
    {
        char *out = NULL;
        size_t out_len = 0;
        int old = 0;
        const char bin[] = "{\"attributePub\":4,\0\"b\":2}";
        CHECK(attrpub_edit(bin, sizeof(bin) - 1, 6, &out, &out_len, &old) == ATTRPUB_ERR_BINARY, "NUL byte accepted");
    }
    for (int i = 1; i < argc; i++) file_case(argv[i]);
    printf(fails ? "RESULT: %d FAILED\n" : "RESULT: all passed\n", fails);
    return fails ? 1 : 0;
}
