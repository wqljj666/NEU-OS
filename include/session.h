#ifndef SESSION_H
#define SESSION_H

#include <map>
#include "fs_types.h"

// 【模块定位】Session 保存“当前终端/当前进程”的运行时状态。
// 它包含当前登录用户、当前目录 inode，以及打开文件表。
// 这些状态不写入虚拟磁盘，因此多终端各自有独立 Session。
// 注意：本项目的打开文件表记录 inode 和读写模式，不模拟完整 POSIX fd 偏移游标；
// write 命令显式传入偏移量，read 命令读取整个文件内容。
class Session {
 public:
  static Session &instance();

  void reset(int root_inode, int user_table_inode);

  int currentDirectory() const;
  void setCurrentDirectory(int inode_id);

  // open_files_ 是模拟打开文件表：key 是 inode 号，value 是 OPEN_READ/OPEN_WRITE 位。
  bool isOpen(int inode_id) const;
  bool canRead(int inode_id) const;
  bool canWrite(int inode_id) const;
  void openFile(int inode_id, int mode);
  void closeFile(int inode_id);

  const userEntry &currentUser() const;
  void setCurrentUser(const userEntry &user);

 private:
  Session() = default;

  int current_directory_ = -1;
  std::map<int, int> open_files_;
  userEntry current_user_{};
};

#endif
