#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# PC end-to-end test of the payload's file handling (launch copy + home screen copy, backup, checked replace,
# repeat run, restore, version 1.0 leftovers, bad inputs).
# usage: [TITLE=PPSAxxxxx] sh tests/run_flow_test.sh [param.json]
#   default title PPSA01547, default file tests/sample_param.json (a made-up file)
set -eu
HERE=$(cd "$(dirname "$0")/.." && pwd)
ORIG=${1:-$HERE/tests/sample_param.json}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
ID=${TITLE:-PPSA01547}
L="$T/system_data/priv/appmeta/$ID/param.json"           # read at game start
LX="$T/system_data/priv/appmeta/external/$ID/param.json" # same, USB extended storage
U="$T/user/appmeta/$ID/param.json"                       # home screen copy
BAK=.pleasewaitfix.bak
STUB="$T/stub.c"
cat > "$STUB" <<'EOF'
#include <stddef.h>
int sceKernelSendNotificationRequest(int a, void *b, size_t c, int d) { (void)a; (void)b; (void)c; (void)d; return 0; }
EOF
build() { # name, extra flags
  name=$1; shift
  gcc -std=gnu11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I"$HERE/tests/stub" -I"$HERE/src" \
      -DFS_ROOT="\"$T\"" -DTITLE_ID="\"$ID\"" "$@" -o "$T/$name" "$HERE/src/main.c" "$HERE/src/attrpub_edit.c" "$STUB"
}
build fix
build restore -DRESTORE
build fix_fw4 -DTEST_FW=0x04510000u
build fix_fw14 -DTEST_FW=0x14230000u
build fix_fw13 -DTEST_FW=0x13600000u
fail() { echo "FAIL: $*"; exit 1; }
sha() { sha256sum "$1" | cut -d' ' -f1; }
reset() { rm -rf "$T/system_data" "$T/user"; }
put() { mkdir -p "$(dirname "$1")"; cp "$ORIG" "$1"; chmod 644 "$1"; }
is_fixed() { # file
  python3 - "$ORIG" "$1" <<'EOF' || fail "$1 is not the original with attributePub 6"
import json, sys
a = json.load(open(sys.argv[1], encoding="utf-8-sig")); b = json.load(open(sys.argv[2], encoding="utf-8-sig"))
assert b["attributePub"] == 6
a["attributePub"] = 6
assert a == b
ra, rb = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
assert len(ra) == len(rb) and sum(x != y for x, y in zip(ra, rb)) == 1
EOF
}
no_leftovers() { [ -z "$(find "$T/system_data" "$T/user" -name '*.tmp' 2>/dev/null)" ] || fail "temporary file left behind"; }
O=$(sha "$ORIG")

# 1. firmware 4.xx: nothing happens
reset; put "$L"; put "$U"
"$T/fix_fw4" >/dev/null || fail "fw4 run exit code"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "fw4 run changed a file"
[ ! -e "$L$BAK" ] && [ ! -e "$U$BAK" ] || fail "fw4 run made a backup"

# 1b. firmware 14.xx: nothing happens (issue #2); 13.60 is still fixed; restore still works on a changed console
reset; put "$L"; put "$U"
"$T/fix_fw14" >/dev/null || fail "fw14 run exit code"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "fw14 run changed a file"
[ ! -e "$L$BAK" ] && [ ! -e "$U$BAK" ] || fail "fw14 run made a backup"
"$T/fix_fw13" >/dev/null || fail "fw13 run exit code"
is_fixed "$L"; is_fixed "$U"
"$T/fix_fw14" >/dev/null || fail "fw14 run on a changed console: exit code"
is_fixed "$L"
"$T/restore" >/dev/null || fail "restore after fw14 run exit code"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "restore after fw14 run"
reset; put "$L"; put "$U"

# 2. restore with no backup
"$T/restore" >/dev/null && fail "restore without backup returned 0"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "restore without backup changed a file"

# 3. normal install: both copies change, both get a backup
"$T/fix" >/dev/null || fail "fix exit code"
is_fixed "$L"; is_fixed "$U"; no_leftovers
[ "$(sha "$L$BAK")" = "$O" ] && [ "$(sha "$U$BAK")" = "$O" ] || fail "backup differs from the original"
[ "$(stat -c %a "$L")" = "644" ] && [ "$(stat -c %a "$U")" = "644" ] || fail "mode changed"
F=$(sha "$L")

# 4. second run changes nothing
"$T/fix" >/dev/null || fail "second fix exit code"
[ "$(sha "$L")" = "$F" ] && [ "$(sha "$U")" = "$F" ] || fail "second fix changed a file"
[ "$(sha "$L$BAK")" = "$O" ] && [ "$(sha "$U$BAK")" = "$O" ] || fail "second fix touched a backup"

# 5. restore puts both back and removes the backups
"$T/restore" >/dev/null || fail "restore exit code"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "restore did not give the originals back"
[ ! -e "$L$BAK" ] && [ ! -e "$U$BAK" ] || fail "backup left after restore"

# 6. console that already ran version 1.0: home screen copy is 6 with a backup, launch copy still 4
reset; put "$L"
"$T/fix" >/dev/null; cp "$L" "$T/fixed_sample"
reset; put "$L"; put "$U"
cp "$U" "$U$BAK"; cp "$T/fixed_sample" "$U"
"$T/fix" >/dev/null || fail "fix after 1.0 exit code"
is_fixed "$L"; is_fixed "$U"
[ "$(sha "$L$BAK")" = "$O" ] && [ "$(sha "$U$BAK")" = "$O" ] || fail "backups wrong after 1.0 upgrade"
"$T/restore" >/dev/null || fail "restore after 1.0 upgrade exit code"
[ "$(sha "$L")" = "$O" ] && [ "$(sha "$U")" = "$O" ] || fail "restore after 1.0 upgrade did not give the originals back"

# 7. an older backup is the true original and must survive a later fix run
reset; put "$L"; put "$U"
printf 'keep me' > "$L$BAK"
"$T/fix" >/dev/null || fail "fix with old backup exit code"
is_fixed "$L"
[ "$(cat "$L$BAK")" = "keep me" ] || fail "old backup overwritten"

# 8. only the home screen copy exists: refuse, change nothing
reset; put "$U"
"$T/fix" >/dev/null && fail "fix without a launch copy returned 0"
[ "$(sha "$U")" = "$O" ] || fail "home screen copy changed without a launch copy"
[ ! -e "$U$BAK" ] || fail "backup made without a launch copy"

# 9. only the launch copy exists
reset; put "$L"
"$T/fix" >/dev/null || fail "launch-only exit code"
is_fixed "$L"
"$T/restore" >/dev/null || fail "launch-only restore exit code"
[ "$(sha "$L")" = "$O" ] || fail "launch-only restore"

# 10. game on USB extended storage
reset; put "$LX"; put "$U"
"$T/fix" >/dev/null || fail "external exit code"
is_fixed "$LX"; is_fixed "$U"

# 11. bad launch copy: nothing may change anywhere, no backup may appear
for bad in '{"titleId":"PPSA01547"}' '{"attributePub":4,"x":{"attributePub":4}}' '{"attributePub":"4"}'; do
  reset; put "$L"; put "$U"
  printf '%s' "$bad" > "$L"; B=$(sha "$L")
  "$T/fix" >/dev/null && fail "bad input accepted: $bad"
  [ "$(sha "$L")" = "$B" ] || fail "bad input changed: $bad"
  [ "$(sha "$U")" = "$O" ] || fail "home screen copy changed after a bad launch copy: $bad"
  [ ! -e "$L$BAK" ] && [ ! -e "$U$BAK" ] || fail "backup made for bad input: $bad"
done

# 12. a bad home screen copy does not stop the fix of the launch copy
reset; put "$L"; put "$U"; printf '{"titleId":"x"}' > "$U"
"$T/fix" >/dev/null || fail "bad home screen copy stopped the fix"
is_fixed "$L"

# 13. nothing installed
reset
"$T/fix" >/dev/null && fail "missing files returned 0"
echo "FLOW TEST: all passed"
