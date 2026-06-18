#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#include <string>
#include "fs_types.h"

// 【模块定位】UserManager 封装虚拟文件系统内部的用户/组管理。
// 它不调用宿主机 Linux 用户系统；所有 userEntry/groupEntry 都保存在 MyFileSystem
// 的 USER_TYPE 元数据文件中，因此 useradd/passwd/groupadd/usermod 可以持久化。
class UserManager {
 public:
  static UserManager &instance();

  // login 只改变当前 Session 的 currentUser，不影响其它终端。
  bool login(const char *name = nullptr, const char *password = nullptr);
  bool exists(const std::string &name) const;
  const userEntry &currentUser() const;

  // 下面接口对应命令层的用户管理命令。
  bool addUser(const std::string &name, const std::string &password, const std::string &parent);
  bool deleteUser(const std::string &name);
  bool changePassword(const std::string &name, const std::string &password);
  bool showUsers() const;

  bool addGroup(const std::string &name);
  bool addUserToGroup(const std::string &user, const std::string &group);
  bool showGroups() const;
  bool canManage(const std::string &owner, const std::string &worker) const;
  bool inGroup(const std::string &user, const std::string &group) const;
  // ownerName/groupName 从 inode 元数据读取，用于 AccessControl 判断权限位。
  const char *ownerName(int inode_id) const;
  const char *groupName(int inode_id) const;
  void setGroupName(int inode_id, const std::string &group);

 private:
  UserManager() = default;
};

#endif
