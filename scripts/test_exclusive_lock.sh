#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

fifo="$TEST_WORK_DIR/exclusive_lock.fifo"
first_raw_log="$LOG_DIR/exclusive_lock_first.raw.log"
second_raw_log="$LOG_DIR/exclusive_lock_second.raw.log"
second_log="$LOG_DIR/exclusive_lock_second.log"
mkfifo "$fifo"

cleanup_lock_test() {
  exec 3>&- 2>/dev/null || true
  if [[ -n "${first_pid:-}" ]] && kill -0 "$first_pid" 2>/dev/null; then
    kill "$first_pid" 2>/dev/null || true
  fi
}
trap 'cleanup_lock_test; cleanup_test_work_dir' EXIT

(
  cd "$TEST_WORK_DIR"
  TERM=xterm "$FS_BIN" <"$fifo"
) >"$first_raw_log" 2>&1 &
first_pid=$!
exec 3>"$fifo"
printf 'Y\nroot\nroot\n' >&3
sleep 0.2

set +e
(
  cd "$TEST_WORK_DIR"
  TERM=xterm timeout "$FS_TIMEOUT" "$FS_BIN" <<'EOF'
N
EOF
) >"$second_raw_log" 2>&1
second_status=$?
set -e
strip_ansi <"$second_raw_log" >"$second_log"

printf 'logout\n' >&3
exec 3>&-
wait "$first_pid"

if [[ "$second_status" -eq 0 ]]; then
  echo "FAIL a second process should not mount an active filesystem"
  exit 1
fi

assert_contains "$second_log" "文件系统已被其他进程使用。" "a second process is rejected while the filesystem is active"
assert_not_contains "$second_log" "Segmentation fault" "exclusive-lock rejection does not crash"
