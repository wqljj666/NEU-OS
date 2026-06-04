#include "client/local_filesystem_client.h"
#include <sstream>
#include "filesystem.h"
#include "fs_types.h"
#include "session.h"
#include "user_manager.h"
#include "volume_manager.h"

namespace {

OperationResult result(bool ok, const std::string &success, const std::string &failure) {
  return {ok, ok ? success : failure};
}

}  // namespace

OperationResult LocalFileSystemClient::mount(bool format) {
  bool ok = format ? VolumeManager::instance().format(root_path)
                   : VolumeManager::instance().open(root_path);
  return result(ok, format ? "文件系统已初始化" : "文件系统已打开",
                "文件系统挂载失败，可能已被其他进程使用");
}

OperationResult LocalFileSystemClient::close() {
  return result(VolumeManager::instance().close(), "文件系统已关闭", "文件系统关闭失败");
}

OperationResult LocalFileSystemClient::login(const std::string &user,
                                             const std::string &password) {
  return result(UserManager::instance().login(user.c_str(), password.c_str()), "登录成功",
                "登录失败，请检查用户名和密码");
}

std::string LocalFileSystemClient::currentUser() const {
  return UserManager::instance().currentUser().user_name;
}

std::string LocalFileSystemClient::currentGroup() const {
  std::string user = currentUser();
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

std::string LocalFileSystemClient::currentPath() const { return FileSystem::instance().currentPath(); }

OperationResult LocalFileSystemClient::changeDirectory(const std::string &path) {
  return result(FileSystem::instance().changeDirectory(path), "已切换目录", "切换目录失败");
}

OperationResult LocalFileSystemClient::createDirectory(const std::string &path) {
  return result(FileSystem::instance().createDirectory(path), "目录创建成功", "目录创建失败");
}

OperationResult LocalFileSystemClient::createFile(const std::string &path,
                                                  const std::string &content) {
  return result(FileSystem::instance().createFile(path, content), "文件创建成功", "文件创建失败");
}

OperationResult LocalFileSystemClient::deleteFile(const std::string &path) {
  return result(FileSystem::instance().deleteFile(path), "文件删除成功", "文件删除失败");
}

OperationResult LocalFileSystemClient::deleteDirectory(const std::string &path) {
  return result(FileSystem::instance().deleteDirectory(path), "目录删除成功", "目录删除失败");
}

OperationResult LocalFileSystemClient::rename(const std::string &source,
                                              const std::string &destination) {
  return result(FileSystem::instance().rename(source, destination), "重命名成功", "重命名失败");
}

OperationResult LocalFileSystemClient::copy(const std::string &source,
                                            const std::string &destination_dir) {
  return result(FileSystem::instance().copy(source, destination_dir), "复制成功", "复制失败");
}

OperationResult LocalFileSystemClient::move(const std::string &source,
                                            const std::string &destination_dir) {
  return result(FileSystem::instance().move(source, destination_dir), "移动成功", "移动失败");
}

OperationResult LocalFileSystemClient::link(const std::string &source,
                                            const std::string &destination) {
  return result(FileSystem::instance().link(source, destination), "硬链接创建成功",
                "硬链接创建失败");
}

OperationResult LocalFileSystemClient::openFile(const std::string &path, const std::string &mode) {
  bool ok = FileSystem::instance().openFile(path, mode) > 0;
  return result(ok, "文件已打开", "打开文件失败");
}

OperationResult LocalFileSystemClient::closeFile(const std::string &path) {
  return result(FileSystem::instance().closeFile(path), "文件已关闭", "关闭文件失败");
}

OperationResult LocalFileSystemClient::readFile(const std::string &path, std::string *content) {
  bool ok = FileSystem::instance().readFileContent(path, content);
  return result(ok, "读取成功", "读取失败，请确认文件已打开且具有读权限");
}

OperationResult LocalFileSystemClient::writeFile(const std::string &path, int position,
                                                 const std::string &content) {
  return result(FileSystem::instance().writeFile(path, position, content), "写入成功",
                "写入失败，请确认文件已打开且具有写权限");
}

OperationResult LocalFileSystemClient::appendFile(const std::string &path,
                                                  const std::string &content) {
  return result(FileSystem::instance().appendFile(path, content), "追加成功",
                "追加失败，请确认文件已打开且具有写权限");
}

OperationResult LocalFileSystemClient::chmod(const std::string &path, int mode) {
  return result(FileSystem::instance().chmod(path, mode), "权限修改成功", "权限修改失败");
}

OperationResult LocalFileSystemClient::chgrp(const std::string &path, const std::string &group) {
  return result(FileSystem::instance().chgrp(path, group), "所属组修改成功", "所属组修改失败");
}

OperationResult LocalFileSystemClient::listDirectory(std::vector<DirectoryEntryInfo> *entries) {
  return result(FileSystem::instance().listDirectoryEntries(entries), "目录已刷新", "读取目录失败");
}

OperationResult LocalFileSystemClient::stat(const std::string &path, FileInfo *info) {
  return result(FileSystem::instance().statInfo(path, info), "属性读取成功", "属性读取失败");
}

OperationResult LocalFileSystemClient::diskUsage(VolumeUsageInfo *usage) {
  if (usage == nullptr) {
    return {false, "空间统计失败"};
  }
  *usage = VolumeManager::instance().usageInfo();
  return {true, "空间统计已刷新"};
}

OperationResult LocalFileSystemClient::listUsers(std::vector<UserInfo> *users) {
  if (users == nullptr) {
    return {false, "用户列表读取失败"};
  }
  *users = UserManager::instance().listUsers();
  return {true, "用户列表已刷新"};
}

OperationResult LocalFileSystemClient::addUser(const std::string &name,
                                               const std::string &password) {
  return result(UserManager::instance().addUser(name, password, currentUser()), "用户添加成功",
                "用户添加失败");
}

OperationResult LocalFileSystemClient::deleteUser(const std::string &name) {
  return result(UserManager::instance().deleteUser(name), "用户删除成功", "用户删除失败");
}

OperationResult LocalFileSystemClient::listGroups(std::vector<GroupInfo> *groups) {
  if (groups == nullptr) {
    return {false, "用户组列表读取失败"};
  }
  *groups = UserManager::instance().listGroups();
  return {true, "用户组列表已刷新"};
}

OperationResult LocalFileSystemClient::addGroup(const std::string &name) {
  return result(UserManager::instance().addGroup(name), "用户组添加成功", "用户组添加失败");
}

OperationResult LocalFileSystemClient::addUserToGroup(const std::string &user,
                                                      const std::string &group) {
  return result(UserManager::instance().addUserToGroup(user, group), "用户已加入用户组",
                "加入用户组失败");
}

OperationResult LocalFileSystemClient::openFiles(std::vector<OpenFileInfo> *files) {
  if (files == nullptr) {
    return {false, "打开文件表读取失败"};
  }
  *files = Session::instance().openFiles();
  return {true, "打开文件表已刷新"};
}
