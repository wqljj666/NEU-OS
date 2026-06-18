#include "user_manager.h"
#include "user_compat.h"

UserManager &UserManager::instance() {
  static UserManager manager;
  return manager;
}

// UserManager 是 C++ 封装层，底层仍复用 user.cpp 中的兼容函数。
// 这样既保留原项目接口，又让 FileSystem/CommandShell 以对象方式调用。
// 验收讲解时可以把 UserManager 看成“用户子系统门面”：
// CommandShell 不直接读写 user_info/group_info，而是通过这里调用持久化用户管理能力。

bool UserManager::login(const char *name, const char *password) { return LogIn(name, password); }

bool UserManager::exists(const std::string &name) const { return Exist(name.c_str()); }

const userEntry &UserManager::currentUser() const { return *GetCurrentUser(); }

bool UserManager::addUser(const std::string &name, const std::string &password,
                          const std::string &parent) {
  return UserAdd(name.c_str(), password.c_str(), parent.c_str());
}

bool UserManager::deleteUser(const std::string &name) { return UserDel(name.c_str()); }

bool UserManager::changePassword(const std::string &name, const std::string &password) {
  return UserPasswd(name.c_str(), password.c_str());
}

bool UserManager::showUsers() const { return ShowUsers(); }

bool UserManager::addGroup(const std::string &name) { return GroupAdd(name.c_str()); }

bool UserManager::addUserToGroup(const std::string &user, const std::string &group) {
  return UserModGroup(user.c_str(), group.c_str());
}

bool UserManager::showGroups() const { return ShowGroups(); }

bool UserManager::canManage(const std::string &owner, const std::string &worker) const {
  return Validate(owner.c_str(), worker.c_str());
}

bool UserManager::inGroup(const std::string &user, const std::string &group) const {
  return UserInGroup(user.c_str(), group.c_str());
}

const char *UserManager::ownerName(int inode_id) const { return GetOwnerName(inode_id); }

const char *UserManager::groupName(int inode_id) const { return GetGroupName(inode_id); }

void UserManager::setGroupName(int inode_id, const std::string &group) {
  SetGroupName(inode_id, group.c_str());
}
