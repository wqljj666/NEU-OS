#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
FS_BIN="$BUILD_DIR/FileSystem"
LOG_DIR="${LOG_DIR:-$REPO_ROOT/test-logs}"
FS_TIMEOUT="${FS_TIMEOUT:-30}"
TEST_WORK_DIR="${TEST_WORK_DIR:-$(mktemp -d "${TMPDIR:-/tmp}/neu-os-fs-test.XXXXXX")}"
TEST_LIB_OWNER_PID="$BASHPID"

mkdir -p "$LOG_DIR"
mkdir -p "$TEST_WORK_DIR"

cleanup_test_work_dir() {
  if [[ "$BASHPID" != "$TEST_LIB_OWNER_PID" ]]; then
    return
  fi
  if [[ "${KEEP_TEST_WORK_DIR:-0}" == "1" ]]; then
    echo "Kept test workspace: $TEST_WORK_DIR"
    return
  fi
  rm -rf "$TEST_WORK_DIR"
}

trap cleanup_test_work_dir EXIT

ensure_build() {
  local cache_file="$BUILD_DIR/CMakeCache.txt"
  local expected_home="CMAKE_HOME_DIRECTORY:INTERNAL=$REPO_ROOT"

  if [[ ! -f "$cache_file" ]] || ! grep -Fqx "$expected_home" "$cache_file"; then
    rm -rf "$BUILD_DIR"
    cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G "Unix Makefiles" >/dev/null
  fi
  cmake --build "$BUILD_DIR" --target FileSystem >/dev/null
}

strip_ansi() {
  perl -pe 's/\e\[[0-9;?]*[ -\/]*[@-~]//g'
}

run_fs() {
  local name="$1"
  local input="$2"
  local raw_log="$LOG_DIR/$name.raw.log"
  local clean_log="$LOG_DIR/$name.log"

  set +e
  (
    cd "$TEST_WORK_DIR"
    if [[ -n "${FS_STACK_KB:-}" ]]; then
      ulimit -s "$FS_STACK_KB"
    fi
    TERM=xterm timeout "$FS_TIMEOUT" "$FS_BIN" <<<"$input"
  ) >"$raw_log" 2>&1
  local status=$?
  set -e

  strip_ansi <"$raw_log" >"$clean_log"

  if [[ "$status" -ne 0 ]]; then
    echo "FAIL $name: FileSystem exited with status $status"
    echo "Log: $clean_log"
    return "$status"
  fi

  echo "$clean_log"
}

assert_contains() {
  local log_file="$1"
  local pattern="$2"
  local message="$3"

  if grep -Fq -- "$pattern" "$log_file"; then
    echo "PASS $message"
  else
    echo "FAIL $message"
    echo "Expected pattern: $pattern"
    echo "Log: $log_file"
    return 1
  fi
}

assert_not_contains() {
  local log_file="$1"
  local pattern="$2"
  local message="$3"

  if grep -Fq -- "$pattern" "$log_file"; then
    echo "FAIL $message"
    echo "Unexpected pattern: $pattern"
    echo "Log: $log_file"
    return 1
  else
    echo "PASS $message"
  fi
}

assert_matches() {
  local log_file="$1"
  local pattern="$2"
  local message="$3"

  if grep -Eq -- "$pattern" "$log_file"; then
    echo "PASS $message"
  else
    echo "FAIL $message"
    echo "Expected regex: $pattern"
    echo "Log: $log_file"
    return 1
  fi
}

assert_count_at_least() {
  local log_file="$1"
  local pattern="$2"
  local minimum="$3"
  local message="$4"
  local count

  count="$(grep -F -- "$pattern" "$log_file" | wc -l)"
  if (( count >= minimum )); then
    echo "PASS $message"
  else
    echo "FAIL $message"
    echo "Expected at least $minimum occurrence(s) of: $pattern"
    echo "Actual occurrence(s): $count"
    echo "Log: $log_file"
    return 1
  fi
}
