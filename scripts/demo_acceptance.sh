#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="$REPO_ROOT/build"
FS_BIN="$BUILD_DIR/FileSystem"
LOG_DIR="${LOG_DIR:-$REPO_ROOT/test-logs}"
DEMO_DELAY="${DEMO_DELAY:-0.8}"

if [[ "${1:-}" == "--fast" ]]; then
  DEMO_DELAY=0.05
fi

mkdir -p "$LOG_DIR"

if [[ ! -x "$FS_BIN" ]]; then
  cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G "Unix Makefiles"
fi
cmake --build "$BUILD_DIR" --target FileSystem >/dev/null

import_file="$LOG_DIR/demo_import.txt"
perl -e 'print "B" x 49152' >"$import_file"

fifo="$(mktemp -u "$LOG_DIR/demo_fifo.XXXXXX")"
mkfifo "$fifo"

cleanup() {
  exec 3>&- 2>/dev/null || true
  rm -f "$fifo"
  if [[ -n "${fs_pid:-}" ]] && kill -0 "$fs_pid" 2>/dev/null; then
    kill "$fs_pid" 2>/dev/null || true
  fi
}
trap cleanup EXIT

(
  cd "$REPO_ROOT"
  TERM=xterm "$FS_BIN" <"$fifo"
) &
fs_pid=$!
exec 3>"$fifo"

pause() {
  sleep "$DEMO_DELAY"
}

section() {
  printf '\n\n==================== %s ====================\n' "$1"
  pause
}

send() {
  local command="$1"
  local note="${2:-$1}"
  printf '\n>>> %s\n' "$note"
  printf '$ %s\n' "$command"
  printf '%s\n' "$command" >&3
  pause
}

demo_multi_terminal_interaction() {
  local raw_log="$LOG_DIR/demo_multi_terminal.raw.log"
  printf '\n>>> 启动第二个终端，读取主终端创建的共享文件，并追加内容\n'
  printf '$ ./build/FileSystem  # 第二个终端选择 N，登录 root/root，读写 /collab.txt\n'
  set +e
  (
    cd "$REPO_ROOT"
    TERM=xterm timeout 5 "$FS_BIN" <<'EOF'
N
root
root
open /collab.txt rw
read /collab.txt
append /collab.txt _from_terminal2
close /collab.txt
create /terminal2_note synced
logout
EOF
  ) >"$raw_log" 2>&1
  local status=$?
  set -e
  perl -pe 's/\e\[[0-9;?]*[ -\/]*[@-~]//g' <"$raw_log"
  if [[ "$status" -ne 0 ]]; then
    printf '多端交互验证失败：第二个终端应能成功挂载并读写共享文件。\n'
    exit 1
  fi
  if ! grep -q 'main_terminal' "$raw_log"; then
    printf '多端交互验证失败：第二个终端没有读到主终端写入的内容。\n'
    exit 1
  fi
  pause
}

section "0. 初始化并登录 root/root"
send "Y" "首次验收演示选择 Y，格式化并初始化文件卷"
send "root" "输入用户名 root"
send "root" "输入密码 root"

section "1. 命令菜单、默认用户与日志开关"
send "help" "展示命令菜单"
send "users" "展示 root 与 usr1-usr8 默认用户；前面的 Y 初始化已经完成格式化"
send "log" "打开底层读写日志"
send "log" "关闭底层读写日志"

section "2. 多级目录、路径解析、创建时写入、open/read/write/append/close"
send "mkdir /proj" "创建一级目录 /proj"
send "mkdir /proj/src" "创建二级目录 /proj/src"
send "cd /proj/src" "进入多级目录"
send "cd ." "当前目录由解析器合成 . 语义，路径保持不变"
send "cd .." "父目录由 inode.parent_inode 合成 .. 语义"
send "cd src" "重新进入 /proj/src"
send "create readme hello_world" "创建文件时一次性写入内容"
send "tree /proj" "递归展示 /proj 文件树"
send "open readme rw" "以读写模式打开文件"
send "read readme" "读取初始内容"
send "write readme 6 OSFS" "从指定偏移写入内容"
send "append readme plus" "追加内容"
send "read readme" "读取写入与追加后的内容"
send "stat readme" "展示 inode、权限、直接块、链接计数"
send "close readme" "关闭文件"
send "cd /" "回到根目录"

section "3. open 模式控制"
send "open /proj/src/readme r" "以只读模式打开"
send "write /proj/src/readme 0 deny" "只读模式写入应被拒绝"
send "close /proj/src/readme" "关闭只读打开"
send "open /proj/src/readme w" "以只写模式打开"
send "read /proj/src/readme" "只写模式读取应被拒绝"
send "close /proj/src/readme" "关闭只写打开"
send "open /proj/src/readme rw" "重新以读写模式打开，供后续复制使用"

section "4. 复制、重命名、移动、硬链接与 unlink"
send "mkdir /archive" "创建复制目标目录"
send "copy /proj/src/readme /archive" "复制文件到 /archive"
send "rename /archive/readme /archive/readme_copy" "重命名复制出的文件"
send "move /archive/readme_copy /proj" "移动文件到 /proj"
send "link /proj/readme_copy /proj/readme_link" "创建共享链接"
send "stat /proj/readme_copy" "展示源名称对应的普通文件 inode"
send "open /proj/readme_link r" "打开链接文件"
send "read /proj/readme_link" "通过链接读取源文件内容"
send "stat /proj/readme_link" "展示两个目录名共享的普通文件 inode 与链接计数"
send "unlink /proj/readme_copy" "删除一个目录名，链接仍然可用"
send "read /proj/readme_link" "源文件仍可经链接读取"
send "unlink /proj/readme_link" "删除最后一个链接"

section "5. load 导入本地大文件、混合索引、df/free"
send "create /proj/imported" "创建导入目标文件"
send "open /proj/imported rw" "打开导入目标"
send "load $import_file /proj/imported" "从本地文件系统导入 49152 字节文件"
send "stat /proj/imported" "展示一级间接索引块和 single_data"
send "df" "展示文件卷块与 inode 使用情况"
send "free" "df/free 同义，展示空间统计"

section "6. 用户、用户组、chmod/chgrp 文件访问控制"
send "useradd guest guest" "新增用户 guest"
send "groupadd dev" "新增用户组 dev"
send "usermod guest dev" "把 guest 加入 dev 组"
send "passwd guest guest2" "root 修改 guest 密码"
send "chgrp dev /proj/imported" "把文件所属组改为 dev"
send "chmod 640 /proj/imported" "设置 owner/group/other 权限"
send "groups" "展示组与成员关系"
send "login guest" "切换到 guest"
send "guest2" "输入 guest 新密码"
send "open /proj/imported r" "guest 作为 dev 组成员可读"
send "read /proj/imported" "读取导入文件内容"
send "close /proj/imported" "关闭导入文件"

section "7. 目录权限语义：r/w/x 分离"
send "login root" "切回 root 准备目录权限演示"
send "root" "输入 root 密码"
send "mkdir /secure" "创建受保护目录"
send "create /secure/known visible" "创建一个已知文件名"
send "chmod 604 /secure/known" "允许其他用户读 known 文件"
send "chmod 701 /secure" "目录仅允许其他用户执行/穿越，不允许列目录或写目录项"
send "login guest" "切换到 guest"
send "guest2" "输入 guest 新密码"
send "cd /secure" "guest 可以进入 execute-only 目录"
send "dir" "没有目录读权限，列目录应被拒绝"
send "open known r" "知道文件名时可以查找并打开"
send "read known" "文件本身可读，所以读取成功"
send "create denied nope" "没有目录写权限，创建应被拒绝"
send "login root" "切回 root"
send "root" "输入 root 密码"
send "cd /" "回根目录"
send "chmod 700 /secure" "去掉其他用户的目录执行权限"
send "login guest" "再次切到 guest"
send "guest2" "输入 guest 新密码"
send "cd /secure" "没有目录执行权限，进入应被拒绝"

section "8. 递归删除与空间回收"
send "login root" "切回 root"
send "root" "输入 root 密码"
send "mkdir /tree" "创建待递归删除目录"
send "mkdir /tree/sub" "创建子目录"
send "create /tree/sub/a alpha" "创建嵌套文件 a"
send "create /tree/sub/b beta" "创建嵌套文件 b"
send "df" "删除前查看空间"
send "deldir /tree" "递归删除目录"
send "df" "删除后查看空间回收"
send "cd /tree" "确认目录已不存在"

section "9. delfile/delete、userdel、clear"
send "create /tmpdel bye" "创建待删除文件"
send "open /tmpdel rw" "打开并读取待删除文件"
send "read /tmpdel" "读取待删除文件"
send "close /tmpdel" "关闭待删除文件"
send "delfile /tmpdel" "用 delfile 删除文件"
send "create /tmpdel2 bye" "创建第二个待删除文件"
send "delete /tmpdel2" "用 delete 别名删除文件"
send "userdel guest" "删除新增用户 guest"
send "login guest" "尝试登录已删除用户"
send "guest2" "输入 guest 密码，应提示用户不存在"
send "clear" "演示清屏命令"

section "10. 多端交互演示"
send "create /collab.txt main_terminal" "主终端创建共享文件 /collab.txt"
send "open /collab.txt rw" "主终端以读写模式打开共享文件"
send "read /collab.txt" "主终端先读取自己的初始内容"
demo_multi_terminal_interaction
send "read /collab.txt" "主终端再次读取，确认第二终端追加内容已同步"
send "close /collab.txt" "主终端关闭共享文件"
send "open /terminal2_note r" "主终端打开第二终端创建的文件"
send "read /terminal2_note" "确认主终端能看到第二终端新建文件"
send "close /terminal2_note" "关闭第二终端创建的文件"
send "logout" "退出系统并保存文件卷"

exec 3>&-
wait "$fs_pid"
trap - EXIT
rm -f "$fifo"

printf '\n演示结束。再次运行可用：%s --fast\n' "$0"
