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
    return {false, "Failed to lock the filesystem for this operation."};
  }
  return action();
}

}  // namespace

OperationResult LocalFileSystemClient::mount(bool format) {
  bool ok = format ? VolumeManager::instance().format(root_path)
                   : VolumeManager::instance().open(root_path);
  return result(ok, format ? "Volume formatted and mounted." : "Volume mounted.",
                "Failed to mount volume.");
}

OperationResult LocalFileSystemClient::formatVolume() {
  if (currentUser() != "root") {
    return {false, "Only root can format the volume."};
  }

  bool ok = VolumeManager::instance().format(root_path);
  if (!ok) {
    return {false, "Failed to format volume."};
  }
  UserManager::instance().login("root", "root");
  return {true, "Volume formatted. Current user reset to root."};
}

OperationResult LocalFileSystemClient::close() {
  return result(VolumeManager::instance().close(), "Volume closed.", "Failed to close volume.");
}

OperationResult LocalFileSystemClient::login(const std::string &user,
                                             const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().login(user.c_str(), password.c_str()), "Login successful.",
                  "Login failed.");
  });
}

OperationResult LocalFileSystemClient::changePassword(const std::string &user,
                                                      const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().changePassword(user, password), "Password updated.",
                  "Failed to update password.");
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
    return result(FileSystem::instance().changeDirectory(path), "Directory changed.",
                  "Failed to change directory.");
  });
}

OperationResult LocalFileSystemClient::createDirectory(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().createDirectory(path), "Directory created.",
                  "Failed to create directory.");
  });
}

OperationResult LocalFileSystemClient::createFile(const std::string &path,
                                                  const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().createFile(path, content), "File created.",
                  "Failed to create file.");
  });
}

OperationResult LocalFileSystemClient::deleteFile(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().deleteFile(path), "File deleted.", "Failed to delete file.");
  });
}

OperationResult LocalFileSystemClient::deleteDirectory(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().deleteDirectory(path), "Directory deleted.",
                  "Failed to delete directory.");
  });
}

OperationResult LocalFileSystemClient::rename(const std::string &source,
                                              const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().rename(source, destination), "Rename successful.",
                  "Rename failed.");
  });
}

OperationResult LocalFileSystemClient::copy(const std::string &source,
                                            const std::string &destination_dir) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().copy(source, destination_dir), "Copy successful.",
                  "Copy failed.");
  });
}

OperationResult LocalFileSystemClient::move(const std::string &source,
                                            const std::string &destination_dir) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().move(source, destination_dir), "Move successful.",
                  "Move failed.");
  });
}

OperationResult LocalFileSystemClient::link(const std::string &source,
                                            const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().link(source, destination), "Link created.",
                  "Failed to create link.");
  });
}

OperationResult LocalFileSystemClient::loadLocalFile(const std::string &local_path,
                                                     const std::string &destination) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().load(local_path, destination), "Import successful.",
                  "Import failed.");
  });
}

OperationResult LocalFileSystemClient::openFile(const std::string &path, const std::string &mode) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().openFile(path, mode) > 0, "File opened.", "Open failed.");
  });
}

OperationResult LocalFileSystemClient::closeFile(const std::string &path) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().closeFile(path), "File closed.", "Close failed.");
  });
}

OperationResult LocalFileSystemClient::readFile(const std::string &path, std::string *content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().readFileContent(path, content), "Read successful.",
                  "Read failed. Make sure the file is open with read permission.");
  });
}

OperationResult LocalFileSystemClient::writeFile(const std::string &path, int position,
                                                 const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().writeFile(path, position, content), "Write successful.",
                  "Write failed. Make sure the file is open with write permission.");
  });
}

OperationResult LocalFileSystemClient::appendFile(const std::string &path,
                                                  const std::string &content) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().appendFile(path, content), "Append successful.",
                  "Append failed. Make sure the file is open with write permission.");
  });
}

OperationResult LocalFileSystemClient::chmod(const std::string &path, int mode) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().chmod(path, mode), "Mode updated.", "chmod failed.");
  });
}

OperationResult LocalFileSystemClient::chgrp(const std::string &path, const std::string &group) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().chgrp(path, group), "Group updated.", "chgrp failed.");
  });
}

OperationResult LocalFileSystemClient::listDirectory(std::vector<DirectoryEntryInfo> *entries) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().listDirectoryEntries(entries), "Directory refreshed.",
                  "Failed to read directory.");
  });
}

OperationResult LocalFileSystemClient::stat(const std::string &path, FileInfo *info) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().statInfo(path, info), "Stat loaded.", "Failed to load stat.");
  });
}

OperationResult LocalFileSystemClient::tree(const std::string &path, std::string *text) {
  return withCommandLock([&]() {
    return result(FileSystem::instance().treeText(path, text), "Tree generated.",
                  "Failed to generate tree.");
  });
}

OperationResult LocalFileSystemClient::diskUsage(VolumeUsageInfo *usage) {
  if (usage == nullptr) {
    return {false, "Missing output buffer."};
  }
  return withCommandLock([&]() {
    *usage = VolumeManager::instance().usageInfo();
    return OperationResult{true, "Disk usage refreshed."};
  });
}

OperationResult LocalFileSystemClient::openFiles(std::vector<OpenFileInfo> *files) {
  if (files == nullptr) {
    return {false, "Missing output buffer."};
  }
  return withCommandLock([&]() {
    *files = Session::instance().openFiles();
    return OperationResult{true, "Open file list refreshed."};
  });
}

OperationResult LocalFileSystemClient::listUsers(std::vector<UserInfo> *users) {
  if (users == nullptr) {
    return {false, "Missing output buffer."};
  }
  return withCommandLock([&]() {
    *users = UserManager::instance().listUsers();
    return OperationResult{true, "User list refreshed."};
  });
}

OperationResult LocalFileSystemClient::addUser(const std::string &name,
                                               const std::string &password) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addUser(name, password,
                                                  UserManager::instance().currentUser().user_name),
                  "User added.", "Failed to add user.");
  });
}

OperationResult LocalFileSystemClient::deleteUser(const std::string &name) {
  return withCommandLock([&]() {
    return result(UserManager::instance().deleteUser(name), "User deleted.", "Failed to delete user.");
  });
}

OperationResult LocalFileSystemClient::listGroups(std::vector<GroupInfo> *groups) {
  if (groups == nullptr) {
    return {false, "Missing output buffer."};
  }
  return withCommandLock([&]() {
    *groups = UserManager::instance().listGroups();
    return OperationResult{true, "Group list refreshed."};
  });
}

OperationResult LocalFileSystemClient::addGroup(const std::string &name) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addGroup(name), "Group added.", "Failed to add group.");
  });
}

OperationResult LocalFileSystemClient::addUserToGroup(const std::string &user,
                                                      const std::string &group) {
  return withCommandLock([&]() {
    return result(UserManager::instance().addUserToGroup(user, group), "User added to group.",
                  "Failed to add user to group.");
  });
}

bool LocalFileSystemClient::logEnabled() const { return VirtualDisk::instance().logEnabled(); }

OperationResult LocalFileSystemClient::toggleLog() {
  return withCommandLock([&]() {
    bool enabled = VirtualDisk::instance().toggleLog();
    return OperationResult{true, enabled ? "Block IO logging enabled." : "Block IO logging disabled."};
  });
}
