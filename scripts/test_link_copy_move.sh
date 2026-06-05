#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs link_copy_move "$(cat <<'EOF'
Y
root
root
mkdir dst
create a
open a
write a 0 hello
link a la
open la
read la
copy a dst
move la dst
cd dst
dir
open a
read a
read la
logout
EOF
)")"

assert_contains "$log_file" "hello" "linked/copied/moved files can be read"
assert_contains "$log_file" "[type]FILE [name]a [owner]root" "copied regular file appears in destination"
assert_contains "$log_file" "[type]FILE [name]la [owner]root" "moved hard-link name appears as a regular file"
assert_not_contains "$log_file" "不存在该文件" "source files were found during link/copy/move"
assert_not_contains "$log_file" "目录中已有该文件" "destination name conflicts did not occur"
assert_not_contains "$log_file" "Segmentation fault" "link/copy/move flow does not crash"
