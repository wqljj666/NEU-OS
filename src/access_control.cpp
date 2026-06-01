#include <string.h>
#include "access_control.h"
#include "user_manager.h"
#include "virtual_disk.h"

AccessControl &AccessControl::instance() {
  static AccessControl control;
  return control;
}

bool AccessControl::isRoot() const {
  return strcmp(UserManager::instance().currentUser().user_name, "root") == 0;
}

bool AccessControl::canAccess(int inode_id, int access) const {
  if (inode_id <= 0) {
    return false;
  }
  if (isRoot()) {
    return true;
  }

  UserManager &users = UserManager::instance();
  int shift = 0;
  if (strcmp(users.ownerName(inode_id), users.currentUser().user_name) == 0) {
    shift = 6;
  } else if (strlen(users.groupName(inode_id)) > 0 &&
             users.inGroup(users.currentUser().user_name, users.groupName(inode_id))) {
    shift = 3;
  }

  int bits = (VirtualDisk::instance().inodeAt(inode_id)->mode >> shift) & 07;
  return (bits & access) == access;
}

bool AccessControl::canRead(int inode_id) const { return canAccess(inode_id, 04); }

bool AccessControl::canWrite(int inode_id) const { return canAccess(inode_id, 02); }

bool AccessControl::canExecute(int inode_id) const { return canAccess(inode_id, 01); }

bool AccessControl::canAccessDirectory(int inode_id, int access) const {
  return inode_id > 0 && VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE &&
         canAccess(inode_id, access);
}

bool AccessControl::canManage(int inode_id) const {
  if (inode_id <= 0) {
    return false;
  }

  UserManager &users = UserManager::instance();
  return users.canManage(users.ownerName(inode_id), users.currentUser().user_name);
}

bool AccessControl::canChangeMode(int inode_id) const {
  if (inode_id <= 0) {
    return false;
  }

  UserManager &users = UserManager::instance();
  return isRoot() || strcmp(users.ownerName(inode_id), users.currentUser().user_name) == 0;
}

bool AccessControl::canChangeGroup(int inode_id, const std::string &group) const {
  if (!canChangeMode(inode_id)) {
    return false;
  }
  if (isRoot()) {
    return true;
  }

  UserManager &users = UserManager::instance();
  return users.inGroup(users.ownerName(inode_id), group);
}
