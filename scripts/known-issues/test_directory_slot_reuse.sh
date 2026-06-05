#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/test-lib.sh"

ensure_build

input=$'Y\nroot\nroot\n'
for i in $(seq 1 1300); do
  input+="create f$i"$'\n'
  input+="delfile f$i"$'\n'
done
input+=$'create final\nstat final\nlogout\n'

log_file="$(run_fs directory_slot_reuse "$input")"

assert_contains "$log_file" "[type]FILE [name]final" "new directory entries reuse deleted slots"
