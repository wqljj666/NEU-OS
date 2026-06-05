#ifndef CLIENT_REMOTE_FILESYSTEM_CLIENT_H
#define CLIENT_REMOTE_FILESYSTEM_CLIENT_H

#include <string>
#include "client/filesystem_client.h"

class RemoteFileSystemClient : public IFileSystemClient {
 public:
  explicit RemoteFileSystemClient(std::string endpoint);

  OperationResult mount(bool format) override;
  OperationResult formatVolume() override;
  OperationResult close() override;
  OperationResult login(const std::string &user, const std::string &password) override;
  OperationResult changePassword(const std::string &user,
                                 const std::string &password) override;

  std::string currentUser() const override;
  std::string currentGroup() const override;
  std::string currentPath() const override;

  OperationResult changeDirectory(const std::string &path) override;
  OperationResult createDirectory(const std::string &path) override;
  OperationResult createFile(const std::string &path, const std::string &content) override;
  OperationResult deleteFile(const std::string &path) override;
  OperationResult deleteDirectory(const std::string &path) override;
  OperationResult rename(const std::string &source, const std::string &destination) override;
  OperationResult copy(const std::string &source, const std::string &destination_dir) override;
  OperationResult move(const std::string &source, const std::string &destination_dir) override;
  OperationResult link(const std::string &source, const std::string &destination) override;
  OperationResult loadLocalFile(const std::string &local_path,
                                const std::string &destination) override;

  OperationResult openFile(const std::string &path, const std::string &mode) override;
  OperationResult closeFile(const std::string &path) override;
  OperationResult readFile(const std::string &path, std::string *content) override;
  OperationResult writeFile(const std::string &path, int position,
                            const std::string &content) override;
  OperationResult appendFile(const std::string &path, const std::string &content) override;

  OperationResult chmod(const std::string &path, int mode) override;
  OperationResult chgrp(const std::string &path, const std::string &group) override;
  OperationResult listDirectory(std::vector<DirectoryEntryInfo> *entries) override;
  OperationResult stat(const std::string &path, FileInfo *info) override;
  OperationResult tree(const std::string &path, std::string *text) override;
  OperationResult diskUsage(VolumeUsageInfo *usage) override;
  OperationResult openFiles(std::vector<OpenFileInfo> *files) override;

  OperationResult listUsers(std::vector<UserInfo> *users) override;
  OperationResult addUser(const std::string &name, const std::string &password) override;
  OperationResult deleteUser(const std::string &name) override;
  OperationResult listGroups(std::vector<GroupInfo> *groups) override;
  OperationResult addGroup(const std::string &name) override;
  OperationResult addUserToGroup(const std::string &user, const std::string &group) override;

  bool logEnabled() const override;
  OperationResult toggleLog() override;

 private:
  OperationResult unavailable() const;

  std::string endpoint_;
};

#endif
