#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="$REPO_ROOT/build"
FS_BIN="$BUILD_DIR/FileSystem"
LOG_DIR="${LOG_DIR:-$REPO_ROOT/test-logs}"
FS_TIMEOUT="${FS_TIMEOUT:-30}"

mkdir -p "$LOG_DIR"

ensure_build() {
  if [[ ! -x "$FS_BIN" ]]; then
    cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G "Unix Makefiles"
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
  TERM=xterm timeout "$FS_TIMEOUT" "$FS_BIN" >"$raw_log" 2>&1 <<<"$input"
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
