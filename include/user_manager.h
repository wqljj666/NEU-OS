#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#include <string>
#include <vector>
#include "client/filesystem_models.h"
#include "fs_types.h"

class UserManager {
 public:
  static UserManager &instance();

  bool login(const char *name = nullptr, const char *password = nullptr);
  bool exists(const std::string &name) const;
  const userEntry &currentUser() const;

  bool addUser(const std::string &name, const std::string &password, const std::string &parent);
  bool deleteUser(const std::string &name);
  bool changePassword(const std::string &name, const std::string &password);
  bool showUsers() const;
  std::vector<UserInfo> listUsers() const;

  bool addGroup(const std::string &name);
  bool addUserToGroup(const std::string &user, const std::string &group);
  bool showGroups() const;
  std::vector<GroupInfo> listGroups() const;
  bool canManage(const std::string &owner, const std::string &worker) const;
  bool inGroup(const std::string &user, const std::string &group) const;
  const char *ownerName(int inode_id) const;
  const char *groupName(int inode_id) const;
  void setGroupName(int inode_id, const std::string &group);

 private:
  UserManager() = default;
};

#endif
