#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$SCRIPT_DIR/test-lib.sh"

ensure_build

fifo="$TEST_WORK_DIR/multi_terminal_first.fifo"
first_raw_log="$LOG_DIR/multi_terminal_first.raw.log"
first_log="$LOG_DIR/multi_terminal_first.log"
second_raw_log="$LOG_DIR/multi_terminal_second.raw.log"
second_log="$LOG_DIR/multi_terminal_second.log"
mkfifo "$fifo"

cleanup_multi_terminal_test() {
  exec 3>&- 2>/dev/null || true
  if [[ -n "${first_pid:-}" ]] && kill -0 "$first_pid" 2>/dev/null; then
    kill "$first_pid" 2>/dev/null || true
  fi
}
trap 'cleanup_multi_terminal_test; cleanup_test_work_dir' EXIT

(
  cd "$TEST_WORK_DIR"
  TERM=xterm "$FS_BIN" <"$fifo"
) >"$first_raw_log" 2>&1 &
first_pid=$!
exec 3>"$fifo"

printf 'Y\nroot\nroot\ncreate /shared.txt hello\n' >&3
sleep 0.5

set +e
(
  cd "$TEST_WORK_DIR"
  TERM=xterm timeout "$FS_TIMEOUT" "$FS_BIN" <<'EOF'
N
root
root
open /shared.txt r
read /shared.txt
create /from_second.txt beta
logout
EOF
) >"$second_raw_log" 2>&1
second_status=$?
set -e

printf 'open /from_second.txt r\nread /from_second.txt\nlogout\n' >&3
exec 3>&-
wait "$first_pid"

strip_ansi <"$first_raw_log" >"$first_log"
strip_ansi <"$second_raw_log" >"$second_log"

if [[ "$second_status" -ne 0 ]]; then
  echo "FAIL a second terminal should be able to mount an active filesystem"
  echo "Log: $second_log"
  exit 1
fi

assert_not_contains "$second_log" "文件系统已被其他进程使用。" "a second terminal can mount while the first is active"
assert_contains "$second_log" "hello" "the second terminal can read data created by the first terminal"
assert_contains "$first_log" "beta" "the first terminal can read data created by the second terminal"
assert_not_contains "$first_log" "当前路径不存在" "the first terminal session remains valid after another terminal command"
assert_not_contains "$second_log" "Segmentation fault" "the second terminal flow does not crash"
assert_not_contains "$first_log" "Segmentation fault" "the first terminal flow does not crash"
