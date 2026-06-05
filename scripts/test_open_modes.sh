#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs open_modes "$(cat <<'EOF'
Y
root
root
create a seed
open a r
write a 0 fail
close a
open a w
read a
close a
open a rw
write a 0 ok
read a
logout
EOF
)")"

assert_contains "$log_file" "文件未以写模式打开" "read-only open rejects writes"
assert_contains "$log_file" "文件未以读模式打开" "write-only open rejects reads"
assert_contains "$log_file" "ok" "read-write open allows writes and reads"
assert_not_contains "$log_file" "错误指令" "open mode syntax is accepted"
assert_not_contains "$log_file" "Segmentation fault" "open mode flow does not crash"
