#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

import_file="$LOG_DIR/large_stack_import.txt"
perl -e 'print "A" x 2097152' >"$import_file"

log_file="$(FS_STACK_KB=1024 run_fs large_load_small_stack "$(cat <<EOF
Y
root
root
create big
open big rw
load $import_file big
stat big
logout
EOF
)")"

assert_contains "$log_file" "[size]2097152 [link]1" "large local imports do not depend on a large process stack"
