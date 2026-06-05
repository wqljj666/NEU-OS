#ifndef ACCESS_CONTROL_H
#define ACCESS_CONTROL_H

#include <string>

class AccessControl {
 public:
  static AccessControl &instance();

  bool isRoot() const;
  bool canAccess(int inode_id, int access) const;
  bool canRead(int inode_id) const;
  bool canWrite(int inode_id) const;
  bool canExecute(int inode_id) const;
  bool canAccessDirectory(int inode_id, int access) const;

  bool canManage(int inode_id) const;
  bool canChangeMode(int inode_id) const;
  bool canChangeGroup(int inode_id, const std::string &group) const;

 private:
  AccessControl() = default;
};

#endif
