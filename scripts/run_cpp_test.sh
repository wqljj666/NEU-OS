#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" -ne 1 ]]; then
  echo "Usage: $0 /path/to/test_binary" >&2
  exit 2
fi

test_binary="$1"
test_work_dir="$(mktemp -d "${TMPDIR:-/tmp}/neu-os-fs-cpp-test.XXXXXX")"

cleanup() {
  rm -rf "$test_work_dir"
}

trap cleanup EXIT

cd "$test_work_dir"
timeout "${CPP_TEST_TIMEOUT:-120}" "$test_binary"
