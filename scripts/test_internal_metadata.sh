#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/test-lib.sh"

ensure_build

log_file="$(run_fs internal_metadata "$(cat <<'EOF'
Y
root
root
dir
groups
logout
EOF
)")"

assert_not_contains "$log_file" "[type]USER" "dir hides internal metadata files"
assert_contains "$log_file" "[group]root" "hidden group metadata remains available to group commands"
