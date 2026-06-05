#include "client/local_filesystem_client.h"
#include "filesystem.h"
#include "fs_types.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"

namespace {

OperationResult result(bool ok, const std::string &success, const std::string &failure) {
  return {ok, ok ? success : failure};
}

class CommandLock {
 public:
  CommandLock() : locked_(VirtualDisk::instance().lockCommand()) {}
  ~CommandLock() {
    if (locked_) {
      VirtualDisk::instance().unlockCommand();
    }
  }

  bool locked() const { return locked_; }

 private:
  bool locked_ = false;
};

template <typename Fn>
OperationResult withCommandLock(Fn action) {
  CommandLock lock;
  if (!lock.locked()) {
    return {false, "无法为本次操作锁定文件系统。"};
  }
  return action();
}

}  // namespace

OperationResult LocalFileSystemClient::mount(bool format) {
  bool ok = format ? VolumeManager::instance().format(root_path)
                   : VolumeManager::instance().open(root_path);
  return result(ok, format ? "文件系统卷已格式化并挂载。" : "文件系统卷已挂载。",
                "挂载文件系统卷失败。");
}

OperationResult LocalFileSystemClient::formatVolume() {
  if (currentUser() != "root") {
    return {false, "只有 root 用户可以格式化文件系统卷。"};
  }

  bool ok = VolumeManager::instance().format(root_path);
  if (!ok) {
    return {false, "格式化文件系统卷失败。"};
  }
  UserManager::instance().login("root", "root");
  return {true, "文件系统卷已格式化，当前用户已重置为 root。"};
}

OperationResult LocalFileSystemClient::close() {
  return result(VolumeManager::instance().close(), "文件系统卷已关闭。", "关闭文件系统卷失败。");
}

OperationResult LocalFileSystemClient::login(const std::string &user,
                                             const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().login(user.c_str(), password.c_str()), "登录成功。",
                  "登录失败。");
  });
}

OperationResult LocalFileSystemClient::changePassword(const std::string &user,
                                                      const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().changePassword(user, password), "密码已更新。",
                  "更新密码失败。");
  });
}

std::string LocalFileSystemClient::currentUser() const {
  CommandLock lock;
  if (!lock.locked()) {
    return "";
  }
  return UserManager::instance().currentUser().user_name;
}

std::string LocalFileSystemClient::currentGroup() const {
  CommandLock lock;
  if (!lock.locked()) {
    return "";
  }
  std::string user = UserManager::instance().currentUser().user_name;
  if (user.empty()) {
    return "";
  }

  std::vector<GroupInfo> groups = UserManager::instance().listGroups();
  for (const GroupInfo &group : groups) {
    if (group.user == user) {
      return group.name;
    }
  }
  return user == "root" ? "root" : "";
}

std::string LocalFileSystemClient::currentPath() const {
  CommandLock lock;
  if (!lock.locked()) {
    return "";
  }
  return FileSystem::instance().currentPath();
}

OperationResult LocalFileSystemClient::changeDirectory(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().changeDirectory(path), "目录切换成功。",
                  "目录切换失败。");
  });
}

OperationResult LocalFileSystemClient::createDirectory(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().createDirectory(path), "目录创建成功。",
                  "目录创建失败。");
  });
}

OperationResult LocalFileSystemClient::createFile(const std::string &path,
                                                  const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().createFile(path, content), "文件创建成功。",
                  "文件创建失败。");
  });
}

OperationResult LocalFileSystemClient::deleteFile(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().deleteFile(path), "文件删除成功。", "文件删除失败。");
  });
}

OperationResult LocalFileSystemClient::deleteDirectory(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().deleteDirectory(path), "目录删除成功。",
                  "目录删除失败。");
  });
}

OperationResult LocalFileSystemClient::rename(const std::string &source,
                                              const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().rename(source, destination), "重命名成功。",
                  "重命名失败。");
  });
}

OperationResult LocalFileSystemClient::copy(const std::string &source,
                                            const std::string &destination_dir) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().copy(source, destination_dir), "复制成功。",
                  "复制失败。");
  });
}

OperationResult LocalFileSystemClient::move(const std::string &source,
                                            const std::string &destination_dir) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().move(source, destination_dir), "移动成功。",
                  "移动失败。");
  });
}

OperationResult LocalFileSystemClient::link(const std::string &source,
                                            const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().link(source, destination), "硬链接创建成功。",
                  "硬链接创建失败。");
  });
}

OperationResult LocalFileSystemClient::loadLocalFile(const std::string &local_path,
                                                     const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().load(local_path, destination), "导入成功。",
                  "导入失败。");
  });
}

OperationResult LocalFileSystemClient::openFile(const std::string &path, const std::string &mode) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().openFile(path, mode) > 0, "文件打开成功。", "打开文件失败。");
  });
}

OperationResult LocalFileSystemClient::closeFile(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().closeFile(path), "文件关闭成功。", "关闭文件失败。");
  });
}

OperationResult LocalFileSystemClient::readFile(const std::string &path, std::string *content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().readFileContent(path, content), "读取成功。",
                  "读取失败，请确认文件已用读权限打开。");
  });
}

OperationResult LocalFileSystemClient::writeFile(const std::string &path, int position,
                                                 const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().writeFile(path, position, content), "写入成功。",
                  "写入失败，请确认文件已用写权限打开。");
  });
}

OperationResult LocalFileSystemClient::appendFile(const std::string &path,
                                                  const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().appendFile(path, content), "追加成功。",
                  "追加失败，请确认文件已用写权限打开。");
  });
}

OperationResult LocalFileSystemClient::chmod(const std::string &path, int mode) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().chmod(path, mode), "权限已更新。", "chmod 执行失败。");
  });
}

OperationResult LocalFileSystemClient::chgrp(const std::string &path, const std::string &group) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().chgrp(path, group), "所属组已更新。", "chgrp 执行失败。");
  });
}

OperationResult LocalFileSystemClient::listDirectory(std::vector<DirectoryEntryInfo> *entries) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().listDirectoryEntries(entries), "目录已刷新。",
                  "读取目录失败。");
  });
}

OperationResult LocalFileSystemClient::stat(const std::string &path, FileInfo *info) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().statInfo(path, info), "属性信息已加载。", "加载属性信息失败。");
  });
}

OperationResult LocalFileSystemClient::tree(const std::string &path, std::string *text) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().treeText(path, text), "目录树已生成。",
                  "生成目录树失败。");
  });
}

OperationResult LocalFileSystemClient::diskUsage(VolumeUsageInfo *usage) {
  if (usage == nullptr) {
    return {false, "缺少输出缓冲区。"};
  }
  return withCommandLock([&]() {
    *usage = VolumeManager::instance().usageInfo();
    return OperationResult{true, "空间统计已刷新。"};
  });
}

OperationResult LocalFileSystemClient::openFiles(std::vector<OpenFileInfo> *files) {
  if (files == nullptr) {
    return {false, "缺少输出缓冲区。"};
  }
  return withCommandLock([&]() {
    *files = Session::instance().openFiles();
    return OperationResult{true, "打开文件表已刷新。"};
  });
}

OperationResult LocalFileSystemClient::listUsers(std::vector<UserInfo> *users) {
  if (users == nullptr) {
    return {false, "缺少输出缓冲区。"};
  }
  return withCommandLock([&]() {
    *users = UserManager::instance().listUsers();
    return OperationResult{true, "用户列表已刷新。"};
  });
}

OperationResult LocalFileSystemClient::addUser(const std::string &name,
                                               const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addUser(name, password,
                                                  UserManager::instance().currentUser().user_name),
                  "用户添加成功。", "添加用户失败。");
  });
}

OperationResult LocalFileSystemClient::deleteUser(const std::string &name) {
  return withCommandLock([&]() {
    return result(UserManager::instance().deleteUser(name), "用户删除成功。", "删除用户失败。");
  });
}

OperationResult LocalFileSystemClient::listGroups(std::vector<GroupInfo> *groups) {
  if (groups == nullptr) {
    return {false, "缺少输出缓冲区。"};
  }
  return withCommandLock([&]() {
    *groups = UserManager::instance().listGroups();
    return OperationResult{true, "用户组列表已刷新。"};
  });
}

OperationResult LocalFileSystemClient::addGroup(const std::string &name) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addGroup(name), "用户组添加成功。", "添加用户组失败。");
  });
}

OperationResult LocalFileSystemClient::addUserToGroup(const std::string &user,
                                                      const std::string &group) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addUserToGroup(user, group), "用户已加入用户组。",
                  "将用户加入用户组失败。");
  });
}

bool LocalFileSystemClient::logEnabled() const { return VirtualDisk::instance().logEnabled(); }

OperationResult LocalFileSystemClient::toggleLog() {
  return withCommandLock([&]() {
    bool enabled = VirtualDisk::instance().toggleLog();
    return OperationResult{true, enabled ? "块 IO 日志已开启。" : "块 IO 日志已关闭。"};
  });
}
