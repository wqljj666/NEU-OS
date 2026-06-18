#include <string.h>
#include "access_control.h"
#include "user_manager.h"
#include "virtual_disk.h"

AccessControl &AccessControl::instance() {
  static AccessControl control;
  return control;
}

//【】判断当前用户是不是 root。
bool AccessControl::isRoot() const {
  // root 是虚拟文件系统内部的管理员用户，不等同于宿主机 Linux root。
  // 从当前 Session / UserManager 中拿当前登录用户。
  return strcmp(UserManager::instance().currentUser().user_name, "root") == 0;
}


//【【】】最核心函数：canAccess()
bool AccessControl::canAccess(int inode_id, int access) const {
  // 【验收讲解】这里实现 owner/group/other 三组权限位的选择过程。
  // 判断顺序与 UNIX 类似：先看当前用户是否 owner；不是 owner 再看是否属于 inode.group；
  // 两者都不是时使用 other 权限。access 传入 04/02/01 组合，分别代表 r/w/x。

  //1 第一步：inode 合法性检查
  if (inode_id <= 0) {
    return false;
  }

  //2 第二步：root 直接通过
  if (isRoot()) {
    // root 在权限判断中直接通过，便于完成验收中的管理操作。
    return true;
  }

  //3 第三步：判断当前用户属于 owner / group / other 哪一类
  UserManager &users = UserManager::instance();

  int shift = 0;
  // 代码用 shift 选择该看哪一组权限：
  // 身份	shift	看 mode 的哪三位
  // 当前用户是 owner	6	高三位 owner
  // 当前用户属于文件所属 group	3	中三位 group
  // 其他用户	0	低三位 other
  if (strcmp(users.ownerName(inode_id), users.currentUser().user_name) == 0) {
    // owner 权限位位于 mode 的高三位。
    shift = 6;
  } else if (strlen(users.groupName(inode_id)) > 0 &&
             users.inGroup(users.currentUser().user_name, users.groupName(inode_id))) {
    // 如果不是 owner，但属于文件所属组，则使用中三位 group 权限。
    shift = 3;
  }

  //4 第四步：从 inode.mode 中取出对应三位
  // 默认 shift=0 表示 other 权限。access 传入 04/02/01 或组合值。
  int bits = (VirtualDisk::instance().inodeAt(inode_id)->mode >> shift) & 07;

  //5 第五步：判断请求权限是否全部满足
  //当前权限 bits 必须包含 access 里要求的全部权限。
  return (bits & access) == access;
}

//【】canRead() / canWrite() / canExecute()：只是对 canAccess() 的包装
bool AccessControl::canRead(int inode_id) const { return canAccess(inode_id, 04); }

bool AccessControl::canWrite(int inode_id) const { return canAccess(inode_id, 02); }

bool AccessControl::canExecute(int inode_id) const { return canAccess(inode_id, 01); }

bool AccessControl::canAccessDirectory(int inode_id, int access) const {
  // 【验收讲解】目录权限和普通文件权限含义不同：
  // r 表示能否列出目录内容；w 表示能否在目录中创建、删除或重命名目录项；
  // x 表示能否进入该目录，或在路径解析时穿越该目录。
  // 因此 create/delete/rename 需要父目录 w+x，cd 和路径穿越主要需要 x。
  return inode_id > 0 && VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE &&
         canAccess(inode_id, access);
}

bool AccessControl::canManage(int inode_id) const {
  // canManage 用于“是否允许管理这个 inode”，主要服务 delete/move/rename/load 等命令。
  // 它保留原项目树形用户的管理关系；chmod/chgrp 则使用更接近 UNIX 的 owner/root 规则。
  if (inode_id <= 0) {
    return false;
  }

  UserManager &users = UserManager::instance();
  // canManage 保留了原项目“root 可以管理下级用户文件”的用户树语义，
  // 同时与新增 chmod/chgrp 的 owner/root 判断分离。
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
  // 非 root 修改组时，只允许改到 owner 所属的组，避免随意冒充其它组。
  return users.inGroup(users.ownerName(inode_id), group);
}
