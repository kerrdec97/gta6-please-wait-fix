/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 kerrdec97
 */
/* GTA VI "Please wait..." fix - one-shot PS5 payload.
 *
 * Sets "attributePub" to 6 in the REGISTERED copies of the game's param.json. The console reads the
 * registered copy when it starts the game, before ShadowMount+ adds the files from
 * /data/homebrew/backports, so a param.json inside the backport folder cannot change it.
 *
 * Which copy is read at game start (SceShellCore 7.61, lnc_app_info.cpp getAppInfoFromDB ->
 * sceAppPromoter::GetAppSysParamFilePath -> path::readJsonFile):
 *   /system_data/priv/appmeta/<TITLE_ID>/param.json            internal SSD and M.2
 *   /system_data/priv/appmeta/external/<TITLE_ID>/param.json   USB extended storage
 * /user/appmeta/<TITLE_ID>/param.json is the copy the home screen uses. Version 1.0 changed only that
 * one, so the game start still saw attributePub 4. All copies that exist are changed now.
 *
 * A backup of every original file is kept next to it. Build with -DRESTORE for the undo payload.
 * Needs a reboot afterwards.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <ps5/kernel.h>

#include "attrpub_edit.h"

#ifndef TITLE_ID
#define TITLE_ID "PPSA01547"
#endif
#ifndef WANT_ATTRPUB
#define WANT_ATTRPUB 6
#endif
#ifndef FIX_VERSION
#define FIX_VERSION "1.2"
#endif
#ifndef FS_ROOT /* only the PC test sets this */
#define FS_ROOT ""
#endif

#define NAME "GTA VI Please Wait Fix " FIX_VERSION
#define BACKUP_SUFFIX ".pleasewaitfix.bak"
#define TMP_SUFFIX ".pleasewaitfix.tmp"
#define MAX_PARAM (1024 * 1024)
#define MAX_PATH_LEN 256

struct target {
    const char *path;
    int launch; /* 1 = read when the game starts, 0 = home screen copy */
};

/* Launch copies first: if one of them cannot be changed, nothing else is touched. */
static const struct target TARGETS[] = {
    { FS_ROOT "/system_data/priv/appmeta/" TITLE_ID "/param.json", 1 },
    { FS_ROOT "/system_data/priv/appmeta/external/" TITLE_ID "/param.json", 1 },
    { FS_ROOT "/user/appmeta/" TITLE_ID "/param.json", 0 },
    { FS_ROOT "/user/appmeta/external/" TITLE_ID "/param.json", 0 },
};
#define N_TARGETS (sizeof(TARGETS) / sizeof(TARGETS[0]))

typedef struct { char unused[45]; char message[3075]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static void notify(const char *fmt, ...) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(req.message, sizeof(req.message), fmt, ap);
    va_end(ap);
    printf("[please-wait-fix] %s\n", req.message);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

/* Full rights for this process only (it exits right after). Used when a file call is refused. */
static void raise_rights(void) {
    pid_t pid = getpid();
    uint8_t caps[16];
    uint8_t attrs[32];
    memset(caps, 0xff, sizeof(caps));
    kernel_set_ucred_uid(pid, 0);
    kernel_set_ucred_ruid(pid, 0);
    kernel_set_ucred_caps(pid, caps);
    if (kernel_get_ucred_attrs(pid, attrs) == 0) {
        attrs[3] |= 0x80;
        kernel_set_ucred_attrs(pid, attrs);
    }
}

static int refused(int e) { return e == EACCES || e == EPERM || e == EROFS; }

static int read_all_once(const char *path, char **data, size_t *len, struct stat *st) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    if (fstat(fd, st) != 0 || st->st_size <= 0 || st->st_size > MAX_PARAM) {
        int e = errno ? errno : EFBIG;
        close(fd);
        errno = e;
        return -1;
    }
    size_t want = (size_t)st->st_size, got = 0;
    char *buf = malloc(want + 1);
    if (!buf) { close(fd); errno = ENOMEM; return -1; }
    while (got < want) {
        ssize_t n = read(fd, buf + got, want - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { int e = n < 0 ? errno : EIO; free(buf); close(fd); errno = e; return -1; }
        got += (size_t)n;
    }
    close(fd);
    buf[want] = 0;
    *data = buf;
    *len = want;
    return 0;
}

static int read_all(const char *path, char **data, size_t *len, struct stat *st) {
    if (read_all_once(path, data, len, st) == 0) return 0;
    if (!refused(errno)) return -1;
    raise_rights();
    return read_all_once(path, data, len, st);
}

static int write_new(const char *path, const char *data, size_t len, const struct stat *like, int excl) {
    int fd = open(path, O_WRONLY | O_CREAT | (excl ? O_EXCL : O_TRUNC), like->st_mode & 0777);
    if (fd < 0) return -1;
    size_t put = 0;
    while (put < len) {
        ssize_t n = write(fd, data + put, len - put);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { int e = n < 0 ? errno : EIO; close(fd); unlink(path); errno = e; return -1; }
        put += (size_t)n;
    }
    /* same mode and owner as the file it stands for; a refusal here is not fatal */
    if (fchmod(fd, like->st_mode & 0777) != 0 || fchown(fd, like->st_uid, like->st_gid) != 0) errno = 0;
    if (fsync(fd) != 0) { int e = errno; close(fd); unlink(path); errno = e; return -1; }
    if (close(fd) != 0) { int e = errno; unlink(path); errno = e; return -1; }
    return 0;
}

static int side_path(char *out, const char *path, const char *suffix) {
    int n = snprintf(out, MAX_PATH_LEN, "%s%s", path, suffix);
    if (n < 0 || n >= MAX_PATH_LEN) { errno = ENAMETOOLONG; return -1; }
    return 0;
}

/* Write `data` to `path` through a checked temporary file and an atomic rename. */
static int replace_file_once(const char *path, const char *data, size_t len, const struct stat *like) {
    char tmp[MAX_PATH_LEN];
    if (side_path(tmp, path, TMP_SUFFIX) != 0) return -1;
    unlink(tmp);
    if (write_new(tmp, data, len, like, 0) != 0) return -1;
    char *check = NULL;
    size_t check_len = 0;
    struct stat st;
    if (read_all_once(tmp, &check, &check_len, &st) != 0) { int e = errno; unlink(tmp); errno = e; return -1; }
    int same = check_len == len && memcmp(check, data, len) == 0;
    free(check);
    if (!same) { unlink(tmp); errno = EIO; return -1; }
    if (rename(tmp, path) == 0) return 0;
    int rename_errno = errno;
    unlink(tmp);
    if (refused(rename_errno)) { errno = rename_errno; return -1; }
    /* Rename refused for another reason: write in place, then read back. */
    if (write_new(path, data, len, like, 0) != 0) return -1;
    if (read_all_once(path, &check, &check_len, &st) != 0) return -1;
    same = check_len == len && memcmp(check, data, len) == 0;
    free(check);
    if (!same) { errno = EIO; return -1; }
    return 0;
}

static int replace_file(const char *path, const char *data, size_t len, const struct stat *like) {
    if (replace_file_once(path, data, len, like) == 0) return 0;
    if (!refused(errno)) return -1;
    raise_rights();
    return replace_file_once(path, data, len, like);
}

enum { ONE_CHANGED, ONE_ALREADY, ONE_MISSING, ONE_BAD, ONE_IOERR };

#ifndef RESTORE
static int backup_once(const char *backup, const char *data, size_t len, const struct stat *like) {
    if (write_new(backup, data, len, like, 1) == 0) return 0;
    return errno == EEXIST ? 0 : -1; /* an older backup is the true original: keep it */
}

/* Fix one copy. *detail = old value (CHANGED), edit code (BAD) or errno (IOERR). */
static int fix_one(const char *path, int *detail) {
    char *data = NULL;
    size_t len = 0;
    struct stat st;
    if (read_all(path, &data, &len, &st) != 0) {
        if (errno == ENOENT || errno == ENOTDIR) return ONE_MISSING;
        *detail = errno;
        return ONE_IOERR;
    }
    char *out = NULL;
    size_t out_len = 0;
    int old = -1;
    int r = attrpub_edit(data, len, WANT_ATTRPUB, &out, &out_len, &old);
    if (r == ATTRPUB_ALREADY) { free(data); return ONE_ALREADY; }
    if (r != ATTRPUB_CHANGED) { free(data); *detail = r; return ONE_BAD; }
    char backup[MAX_PATH_LEN];
    int ok = side_path(backup, path, BACKUP_SUFFIX) == 0;
    if (ok && backup_once(backup, data, len, &st) != 0) {
        ok = 0;
        if (refused(errno)) {
            raise_rights();
            ok = backup_once(backup, data, len, &st) == 0;
        }
    }
    if (ok) ok = replace_file(path, out, out_len, &st) == 0;
    int e = errno;
    free(out);
    free(data);
    if (!ok) { *detail = e; return ONE_IOERR; }
    *detail = old;
    return ONE_CHANGED;
}

static int run(void) {
    uint32_t fw = kernel_get_fw_version();
    if ((fw >> 24) < 5) {
        notify(NAME ": not needed on firmware 4.xx. Nothing changed.");
        return 0;
    }
    /* Firmware 14 refuses attributePub 6 when param.json has no acSizeInGib, and then the game waits for ever
     * (seen on 14.23, issue #2). GTA VI has none, so the fix must not be used there. */
    if ((fw >> 24) >= 0x14) {
        notify(NAME ": not for firmware 14.xx, where it stops the game. Nothing changed. If an older version of this "
               "fix was used here, send the restore ELF, then restart the PS5.");
        return 0;
    }
    int changed = 0, launch_seen = 0, launch_changed = 0, old = -1;
    for (size_t i = 0; i < N_TARGETS; i++) {
        const struct target *t = &TARGETS[i];
        if (!t->launch && launch_seen == 0) {
            /* launch copies come first in the list: none exists, so stop before touching anything */
            notify(NAME ": " TITLE_ID " is not installed on this console (no %s). Nothing changed.",
                   TARGETS[0].path);
            return 1;
        }
        int detail = 0;
        int r = fix_one(t->path, &detail);
        printf("[please-wait-fix] %s -> result %d detail %d\n", t->path, r, detail);
        if (r == ONE_MISSING) continue;
        if (t->launch) launch_seen++;
        if (r == ONE_CHANGED) {
            changed++;
            if (t->launch) { launch_changed++; old = detail; }
        } else if ((r == ONE_BAD || r == ONE_IOERR) && t->launch) {
            const char *tail = changed ? "Another copy was already changed: send the restore ELF to undo it."
                                       : "Nothing changed.";
            if (r == ONE_BAD)
                notify(NAME ": unexpected param.json for " TITLE_ID " (code %d). %s", detail, tail);
            else
                notify(NAME ": cannot change %s (error %d). %s", t->path, detail, tail);
            return 1;
        }
        /* a home screen copy that cannot be changed does not stop the fix: the game start does not read it */
    }
    if (launch_changed)
        notify(NAME ": " TITLE_ID " fixed (attributePub %d -> %d). Restart the PS5 now, load your usual "
               "payloads, then start the game.", old, WANT_ATTRPUB);
    else
        notify(NAME ": " TITLE_ID " is already fixed (attributePub %d). If you have not restarted the PS5 "
               "since the fix, restart it now.", WANT_ATTRPUB);
    return 0;
}
#else
static int run(void) {
    int restored = 0, failed = 0, last_errno = 0;
    for (size_t i = 0; i < N_TARGETS; i++) {
        const char *path = TARGETS[i].path;
        char backup[MAX_PATH_LEN];
        char *data = NULL;
        size_t len = 0;
        struct stat st;
        if (side_path(backup, path, BACKUP_SUFFIX) != 0) continue;
        if (read_all(backup, &data, &len, &st) != 0) {
            if (errno != ENOENT && errno != ENOTDIR) { failed++; last_errno = errno; }
            continue;
        }
        if (replace_file(path, data, len, &st) != 0) {
            failed++;
            last_errno = errno;
            printf("[please-wait-fix] cannot restore %s (error %d)\n", path, last_errno);
        } else {
            unlink(backup);
            restored++;
            printf("[please-wait-fix] restored %s\n", path);
        }
        free(data);
    }
    if (failed) {
        notify(NAME " (restore): %d file(s) could not be put back (error %d), %d restored.", failed,
               last_errno, restored);
        return 1;
    }
    if (!restored) {
        notify(NAME " (restore): no backup found for " TITLE_ID ". Nothing changed.");
        return 1;
    }
    notify(NAME " (restore): " TITLE_ID " param.json is back to the original. Restart the PS5 now.");
    return 0;
}
#endif

int main(void) {
    printf("[please-wait-fix] " NAME " for " TITLE_ID "\n");
    return run();
}
