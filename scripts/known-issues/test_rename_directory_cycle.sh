#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs rename_directory_cycle "$(cat <<'EOF'
Y
root
root
mkdir a
mkdir a/b
rename a a/b/a
cd /a
dir
logout
EOF
)")"

assert_contains "$log_file" "root:/a>" "rejecting a directory cycle keeps the source reachable"
assert_contains "$log_file" "[type]DIRE [name]b" "rejecting a directory cycle preserves the subtree"
