#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <iostream>
#include "file_service.h"
#include "print.h"
#include "session.h"
#include "virtual_disk.h"

// 用户/组管理存储在虚拟卷内部的 USER_TYPE 文件中：
// user_info 是 userEntry 数组，group_info 是 groupEntry 数组。
// 这样新增用户、修改密码、加入用户组都能随 MyFileSystem 持久化。
//
// 原项目保留了树形用户管理：用户记录中的 parent 表示管理关系，
// 上级用户可以管理下级用户的文件；v3 又叠加了 UNIX-like owner/group/other 权限。
static int group_info_id() { return VirtualDisk::instance().superBlockAt()->group_info_id; }

static bool get_parent(const char *worker, char *buf) {
  inode *n = VirtualDisk::instance().inodeAt(VirtualDisk::instance().superBlockAt()->user_info_id);
  int len = n->length / sizeof(userEntry);

  for (int i = 0; i < len; ++i) {
    userEntry entry;
    FileService::instance().readEntry(n->id, i, sizeof(userEntry), (char *)&entry);

    if (strcmp(entry.user_name, worker) == 0) {
      memcpy(buf, entry.parent, sizeof(entry.parent));
      return true;
    }
  }

  return false;
}

// 检查用户名和密码是否匹配。
// user_info 是虚拟卷内部文件，所以登录校验读取的是 MyFileSystem 中的用户记录，
// 不是宿主机 /etc/passwd 或 Linux 账户。
static bool check(const char *name, const char *passwd) {
  inode *n = VirtualDisk::instance().inodeAt(VirtualDisk::instance().superBlockAt()->user_info_id);
  int len = n->length / sizeof(userEntry);

  for (int i = 0; i < len; ++i) {
    userEntry entry;
    FileService::instance().readEntry(n->id, i, sizeof(userEntry), (char *)&entry);

    if (strcmp(entry.user_name, name) == 0) {
      if (strcmp(passwd, entry.user_passwd) == 0) {
        // 登录成功只改变当前终端 Session，不会影响其它终端。
        Session::instance().setCurrentUser(entry);
        return true;
      } else {
        return false;
      }
    }
  }

  fprintf(stderr, "用户不存在\n");
  return false;
}

// 检查一个用户是否存在，并返回下标
static int exist(const char *name) {
  inode *n = VirtualDisk::instance().inodeAt(VirtualDisk::instance().superBlockAt()->user_info_id);
  int len = n->length / sizeof(userEntry);
  int i;

  for (i = 0; i < len; ++i) {
    userEntry entry;
    FileService::instance().readEntry(n->id, i, sizeof(userEntry), (char *)&entry);

    if (strcmp(entry.user_name, name) == 0) {
      return i;
    }
  }

  return -1;
}

// 把一个用户的所有孩子的父亲，修改为给定的父亲
static void change_parent(const char *name, const char *parent) {
  inode *n = VirtualDisk::instance().inodeAt(VirtualDisk::instance().superBlockAt()->user_info_id);
  int len = n->length / sizeof(userEntry);

  for (int i = 0; i < len; ++i) {
    userEntry entry;
    FileService::instance().readEntry(n->id, i, sizeof(userEntry), (char *)&entry);

    if (strcmp(entry.parent, name) == 0) {
      memcpy(entry.parent, parent, sizeof(entry.parent));
      FileService::instance().writeEntry(n->id, i, sizeof(userEntry), (const char *)&entry);
    }
  }
}

bool Exist(const char *name) { return exist(name) >= 0; }

bool LogIn(const char *name, const char *passwd) {
  // login 只改变当前终端的 Session.currentUser。
  // 多终端同时运行时，另一个终端登录的用户不会被这里覆盖。
  std::string n, p;

  if (name != nullptr) {
    n = name;
  } else {
    std::cout << "请输入用户名: " << std::flush;
    std::cin >> n;
  }

  if (passwd != nullptr) {
    p = passwd;
  } else {
    std::cout << "请输入密码: " << std::flush;
    std::cin >> p;
  }

  if (check(n.c_str(), p.c_str()) == false) {
    fprintf(stderr, "密码不匹配\n");
    return false;
  }

  return true;
}

const userEntry *GetCurrentUser() { return &Session::instance().currentUser(); }

// 检查worker是否有权限操作owner的文件
bool Validate(const char *owner, const char *worker) {
  // 特殊处理初始化阶段。
  if (strlen(worker) == 0 || strlen(owner) == 0) {
    return true;
  }

  char owner_buf[MAX_NAME_LENGTH];

  // root的父亲是root，所以可以打断loop
  // 如果owner的祖先中，不存在worker，说明worker无权限访问owner的文件。
  while (strcmp(owner, worker) != 0 && strcmp(owner, "root") != 0) {
    char buf[MAX_NAME_LENGTH];
    memset(buf, 0, MAX_NAME_LENGTH);
    get_parent(owner, buf);
    memcpy(owner_buf, buf, MAX_NAME_LENGTH);
    owner = owner_buf;
  }

  return strcmp(owner, worker) == 0;
}

// 【验收讲解】新增用户就是在 user_info 文件中追加一个 userEntry。
// 因为 user_info 本身是虚拟磁盘中的 USER_TYPE 文件，所以 format 后会重建，
// open 已有文件卷时则能恢复上次保存的用户和密码。
bool UserAdd(const char *name, const char *passwd, const char *parent) {
  if (exist(name) >= 0) {
    fprintf(stderr, "该用户已存在.\n");
    return false;
  }

  size_t name_len = strlen(name);
  size_t passwd_len = strlen(passwd);
  size_t parent_len = strlen(parent);

  if (name_len >= MAX_NAME_LENGTH || passwd_len >= MAX_NAME_LENGTH ||
      parent_len >= MAX_NAME_LENGTH) {
    fprintf(stderr, "用户名、密码或父用户名称过长\n");
    return false;
  }

  userEntry entry;
  memset(&entry, 0, sizeof(userEntry));
  memcpy(entry.user_name, name, name_len);
  memcpy(entry.user_passwd, passwd, passwd_len);
  memcpy(entry.parent, parent, parent_len);
  // 把信息 append 到 user_info 文件中；这是一个持久化的定长记录表。
  FileService::instance().append(VirtualDisk::instance().superBlockAt()->user_info_id, sizeof(entry),
                                 (const char *)&entry);
  return true;
}

// 删除用户就是把user_info中对应的userEntry清空，并把它的孩子的父亲改为它的父亲。
// 但是需要判断是否允许删除。
bool UserDel(const char *name) {
  int index = exist(name);

  if (index < 0) {
    fprintf(stderr, "该用户不存在\n");
    return false;
  }

  if (strcmp(name, GetCurrentUser()->user_name) == 0) {
    fprintf(stderr, "不可以删除当前用户\n");
    return false;
  }

  if (Validate(name, GetCurrentUser()->user_name) == false) {
    fprintf(stderr, "无删除权限\n");
    return false;
  }

  userEntry del_user;
  FileService::instance().readEntry(VirtualDisk::instance().superBlockAt()->user_info_id, index,
                                    sizeof(userEntry), (char *)&del_user);

  // root -> b -> a -> c -> d
  change_parent(name, del_user.parent);
  userEntry entry;
  memset(&entry, 0, sizeof(entry));
  // 覆盖对应位置。
  FileService::instance().writeEntry(VirtualDisk::instance().superBlockAt()->user_info_id, index,
                                     sizeof(entry), (const char *)&entry);
  return true;
}

bool UserPasswd(const char *name, const char *passwd) {
  // passwd 修改的是 user_info 中的定长 userEntry 记录。
  // root 可以修改任何虚拟用户密码；普通用户只能修改自己的密码。
  int index = exist(name);
  if (index < 0) {
    fprintf(stderr, "该用户不存在\n");
    return false;
  }

  if (passwd == nullptr || strlen(passwd) >= MAX_PASSWD_LENGTH) {
    fprintf(stderr, "密码过长\n");
    return false;
  }

  const char *current = GetCurrentUser()->user_name;
  // root 可以改任意用户密码；普通用户只能改自己的密码。
  if (strcmp(current, "root") != 0 && strcmp(current, name) != 0) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  userEntry entry;
  FileService::instance().readEntry(VirtualDisk::instance().superBlockAt()->user_info_id, index,
                                    sizeof(userEntry), (char *)&entry);
  memset(entry.user_passwd, 0, sizeof(entry.user_passwd));
  strncpy(entry.user_passwd, passwd, MAX_PASSWD_LENGTH - 1);
  FileService::instance().writeEntry(VirtualDisk::instance().superBlockAt()->user_info_id, index,
                                     sizeof(entry), (const char *)&entry);

  if (strcmp(current, name) == 0) {
    Session::instance().setCurrentUser(entry);
  }
  return true;
}

bool ShowUsers() {
  inode *n = VirtualDisk::instance().inodeAt(VirtualDisk::instance().superBlockAt()->user_info_id);
  int len = n->length / sizeof(userEntry);
  int i;

  for (i = 0; i < len; ++i) {
    userEntry entry;
    FileService::instance().readEntry(n->id, i, sizeof(userEntry), (char *)&entry);
    if (strlen(entry.user_name) > 0) {
      PRINT_FONT_YEL;
      fprintf(stdout, "[name]%s [parent]%s\n", entry.user_name, entry.parent);
      PRINT_FONT_BLA;
    }
  }

  return true;
}

bool GroupAdd(const char *name) {
  // groupadd 不是创建宿主机用户组，而是在虚拟文件系统 group_info 中写入组记录。
  // group_info 的持久化方式与 user_info 一样，都是 USER_TYPE 文件中的定长数组。
  int gid = group_info_id();
  if (gid <= 0) {
    fprintf(stderr, "组信息不存在\n");
    return false;
  }

  if (strlen(name) >= MAX_NAME_LENGTH) {
    fprintf(stderr, "组名过长\n");
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(gid);
  int len = n->length / sizeof(groupEntry);
  for (int i = 0; i < len; ++i) {
    groupEntry entry;
    FileService::instance().readEntry(gid, i, sizeof(entry), (char *)&entry);
    if (strlen(entry.user_name) == 0 && strcmp(entry.group_name, name) == 0) {
      fprintf(stderr, "该组已存在\n");
      return false;
    }
  }

  // group_info 中 user_name 为空的记录表示“组本身”；
  // user_name 非空的记录表示“某用户属于某组”。
  groupEntry entry;
  memset(&entry, 0, sizeof(entry));
  strncpy(entry.group_name, name, MAX_NAME_LENGTH - 1);
  FileService::instance().append(gid, sizeof(entry), (const char *)&entry);
  return true;
}

bool UserInGroup(const char *user, const char *group) {
  if (strcmp(user, "root") == 0) {
    // root 被视为属于所有组，简化管理员操作。
    return true;
  }

  int gid = group_info_id();
  if (gid <= 0) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(gid);
  int len = n->length / sizeof(groupEntry);
  for (int i = 0; i < len; ++i) {
    groupEntry entry;
    FileService::instance().readEntry(gid, i, sizeof(entry), (char *)&entry);
    if (strcmp(entry.group_name, group) == 0 && strcmp(entry.user_name, user) == 0) {
      return true;
    }
  }

  return false;
}

bool UserModGroup(const char *user, const char *group) {
  // usermod user group 通过追加 groupEntry 建立“用户属于组”的关系。
  // AccessControl 判断 group 权限时，会查询这些成员记录。
  if (strlen(GetCurrentUser()->user_name) > 0 &&
      strcmp(GetCurrentUser()->user_name, "root") != 0) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (!Exist(user)) {
    fprintf(stderr, "该用户不存在\n");
    return false;
  }

  int gid = group_info_id();
  if (gid <= 0) {
    fprintf(stderr, "组信息不存在\n");
    return false;
  }

  bool group_exists = false;
  inode *n = VirtualDisk::instance().inodeAt(gid);
  int len = n->length / sizeof(groupEntry);
  for (int i = 0; i < len; ++i) {
    groupEntry entry;
    FileService::instance().readEntry(gid, i, sizeof(entry), (char *)&entry);
    if (strlen(entry.user_name) == 0 && strcmp(entry.group_name, group) == 0) {
      group_exists = true;
      break;
    }
  }

  if (!group_exists) {
    fprintf(stderr, "该组不存在\n");
    return false;
  }

  if (UserInGroup(user, group)) {
    return true;
  }

  groupEntry entry;
  memset(&entry, 0, sizeof(entry));
  strncpy(entry.group_name, group, MAX_NAME_LENGTH - 1);
  strncpy(entry.user_name, user, MAX_NAME_LENGTH - 1);
  FileService::instance().append(gid, sizeof(entry), (const char *)&entry);
  return true;
}

bool ShowGroups() {
  int gid = group_info_id();
  if (gid <= 0) {
    fprintf(stderr, "组信息不存在\n");
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(gid);
  int len = n->length / sizeof(groupEntry);
  for (int i = 0; i < len; ++i) {
    groupEntry entry;
    FileService::instance().readEntry(gid, i, sizeof(entry), (char *)&entry);
    if (strlen(entry.group_name) > 0) {
      if (strlen(entry.user_name) == 0) {
        fprintf(stdout, "[group]%s\n", entry.group_name);
      } else {
        fprintf(stdout, "[group]%s [user]%s\n", entry.group_name, entry.user_name);
      }
    }
  }

  return true;
}

const char *GetOwnerName(int index) { return VirtualDisk::instance().inodeAt(index)->owner_name; }

const char *GetGroupName(int index) { return VirtualDisk::instance().inodeAt(index)->group_name; }

void SetGroupName(int index, const char *group) {
  inode *n = VirtualDisk::instance().inodeAt(index);
  memset(n->group_name, 0, sizeof(n->group_name));
  strncpy(n->group_name, group, MAX_NAME_LENGTH - 1);
}
