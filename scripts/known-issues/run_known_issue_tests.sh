#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODE="${1:-expect-fail}"

if [[ "$MODE" != "expect-fail" && "$MODE" != "require-pass" ]]; then
  echo "Usage: $0 [expect-fail|require-pass]" >&2
  exit 2
fi

tests=(
  "$SCRIPT_DIR/test_delete_large_file_releases_index.sh"
  "$SCRIPT_DIR/test_copy_closed_source.sh"
  "$SCRIPT_DIR/test_directory_slot_reuse.sh"
  "$SCRIPT_DIR/test_rename_directory_cycle.sh"
  "$SCRIPT_DIR/test_delete_current_directory.sh"
  "$SCRIPT_DIR/test_large_load_small_stack.sh"
)

failed=0
for test_script in "${tests[@]}"; do
  test_name="$(basename "$test_script")"
  echo "==> $test_name"

  set +e
  bash "$test_script"
  status=$?
  set -e

  if [[ "$MODE" == "expect-fail" ]]; then
    if [[ "$status" -eq 0 ]]; then
      echo "XPASS $test_name: known issue is no longer reproducible"
      failed=1
    else
      echo "XFAIL $test_name: known issue reproduced"
    fi
  elif [[ "$status" -ne 0 ]]; then
    echo "FAIL $test_name: known issue has not been fixed"
    failed=1
  else
    echo "PASS $test_name"
  fi
done

if [[ "$failed" -ne 0 ]]; then
  exit 1
fi

if [[ "$MODE" == "expect-fail" ]]; then
  echo "All tracked known issues were reproduced."
else
  echo "All tracked known issues were fixed."
fi
