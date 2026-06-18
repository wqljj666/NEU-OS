#include "session.h"

//Session服务于多终端扩展
// 一个进程内维护一个 Session。多终端演示时，每个终端进程都有自己的 Session 实例。

Session &Session::instance() {
  static Session session;
  return session;
}

//1 【】Session::reset()：初始化当前终端状态
//1. 当前目录设置为根目录
// 2. 清空当前终端的打开文件表
// 3. 把用户表文件默认放入打开表：因为用户表、用户组表是系统内部管理文件，login、useradd、passwd 这类操作需要内部读写它们。
void Session::reset(int root_inode, int user_table_inode) {
  // Session 是“当前终端”的运行时状态：当前目录、当前用户和打开文件表。
  // 它不写入磁盘，因此多终端各自维护自己的 open 状态。
  // format/open 文件卷后重置 Session，表示新的命令会话从根目录重新开始。
  current_directory_ = root_inode;
  open_files_.clear();
  if (user_table_inode > 0) {
    // 用户表需要在登录/用户管理时内部读写，默认放入打开表。
    //2 【】open_files_ 是你的“打开文件表”
    open_files_[user_table_inode] = OPEN_READ | OPEN_WRITE;
  }
}

// 相对路径解析会从这里取得起点；cd 修改的是这个 inode 号。
int Session::currentDirectory() const { return current_directory_; }

// cd 只影响当前 Session，不会修改目录文件，也不会影响其它终端。
void Session::setCurrentDirectory(int inode_id) { current_directory_ = inode_id; }

// 打开文件表以 inode 号为 key；本项目不额外模拟 POSIX fd 编号。
bool Session::isOpen(int inode_id) const { return open_files_.count(inode_id) > 0; }

bool Session::canRead(int inode_id) const {
  // 打开模式只约束本终端；真正的文件权限仍由 AccessControl 判断。
  auto it = open_files_.find(inode_id);
  return it != open_files_.end() && (it->second & OPEN_READ);
}

bool Session::canWrite(int inode_id) const {
  auto it = open_files_.find(inode_id);
  return it != open_files_.end() && (it->second & OPEN_WRITE);
}


void Session::openFile(int inode_id, int mode) { open_files_[inode_id] = mode; }

// close 只移除打开表项，不删除文件，也不释放 inode/数据块。
void Session::closeFile(int inode_id) { open_files_.erase(inode_id); }

// login/logout 相关逻辑读取这里的当前虚拟用户；它不是宿主机 Linux 用户。
const userEntry &Session::currentUser() const { return current_user_; }

// login 成功后只切换当前 Session 用户，不影响其它终端已经登录的用户。
void Session::setCurrentUser(const userEntry &user) { current_user_ = user; }
