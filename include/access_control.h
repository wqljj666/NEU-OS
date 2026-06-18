#ifndef ACCESS_CONTROL_H
#define ACCESS_CONTROL_H

#include <string>

// 【模块定位】AccessControl 集中处理权限判断。
// 它解释 inode.mode 中的 owner/group/other 权限位，并区分 root、文件所有者、
// 所属组成员和 other 用户。目录权限的 r/w/x 会由 canAccessDirectory 使用。
class AccessControl {
 public:
  static AccessControl &instance();

  bool isRoot() const;
  bool canAccess(int inode_id, int access) const;  // access 使用 04/02/01 或组合值。
  bool canRead(int inode_id) const;
  bool canWrite(int inode_id) const;
  bool canExecute(int inode_id) const;
  bool canAccessDirectory(int inode_id, int access) const;

  // 管理权限用于 delete/chmod/chgrp 等元数据操作，不等同于普通读写权限。
  bool canManage(int inode_id) const;
  bool canChangeMode(int inode_id) const;
  bool canChangeGroup(int inode_id, const std::string &group) const;

 private:
  AccessControl() = default;
};

#endif
