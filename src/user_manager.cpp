#include <string.h>
#include "user_manager.h"
#include "file_service.h"
#include "user_compat.h"
#include "virtual_disk.h"

UserManager &UserManager::instance() {
  static UserManager manager;
  return manager;
}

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

std::vector<UserInfo> UserManager::listUsers() const {
  std::vector<UserInfo> users;
  int user_inode = VirtualDisk::instance().superBlockAt()->user_info_id;
  if (user_inode <= 0) {
    return users;
  }

  inode *table = VirtualDisk::instance().inodeAt(user_inode);
  int length = table->length / static_cast<int>(sizeof(userEntry));
  for (int i = 0; i < length; ++i) {
    userEntry entry{};
    FileService::instance().readEntry(user_inode, i, sizeof(userEntry),
                                      reinterpret_cast<char *>(&entry));
    if (strlen(entry.user_name) > 0) {
      users.push_back({entry.user_name, entry.parent});
    }
  }
  return users;
}

bool UserManager::addGroup(const std::string &name) { return GroupAdd(name.c_str()); }

bool UserManager::addUserToGroup(const std::string &user, const std::string &group) {
  return UserModGroup(user.c_str(), group.c_str());
}

bool UserManager::showGroups() const { return ShowGroups(); }

std::vector<GroupInfo> UserManager::listGroups() const {
  std::vector<GroupInfo> groups;
  int group_inode = VirtualDisk::instance().superBlockAt()->group_info_id;
  if (group_inode <= 0) {
    return groups;
  }

  inode *table = VirtualDisk::instance().inodeAt(group_inode);
  int length = table->length / static_cast<int>(sizeof(groupEntry));
  for (int i = 0; i < length; ++i) {
    groupEntry entry{};
    FileService::instance().readEntry(group_inode, i, sizeof(groupEntry),
                                      reinterpret_cast<char *>(&entry));
    if (strlen(entry.group_name) > 0) {
      groups.push_back({entry.group_name, entry.user_name});
    }
  }
  return groups;
}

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
