#ifndef CLIENT_FILESYSTEM_CLIENT_H
#define CLIENT_FILESYSTEM_CLIENT_H

#include <string>
#include <vector>
#include "client/filesystem_models.h"

class IFileSystemClient {
 public:
  virtual ~IFileSystemClient() = default;

  virtual OperationResult mount(bool format) = 0;
  virtual OperationResult formatVolume() = 0;
  virtual OperationResult close() = 0;
  virtual OperationResult login(const std::string &user, const std::string &password) = 0;
  virtual OperationResult changePassword(const std::string &user,
                                         const std::string &password) = 0;

  virtual std::string currentUser() const = 0;
  virtual std::string currentGroup() const = 0;
  virtual std::string currentPath() const = 0;

  virtual OperationResult changeDirectory(const std::string &path) = 0;
  virtual OperationResult createDirectory(const std::string &path) = 0;
  virtual OperationResult createFile(const std::string &path, const std::string &content) = 0;
  virtual OperationResult deleteFile(const std::string &path) = 0;
  virtual OperationResult deleteDirectory(const std::string &path) = 0;
  virtual OperationResult rename(const std::string &source, const std::string &destination) = 0;
  virtual OperationResult copy(const std::string &source, const std::string &destination_dir) = 0;
  virtual OperationResult move(const std::string &source, const std::string &destination_dir) = 0;
  virtual OperationResult link(const std::string &source, const std::string &destination) = 0;
  virtual OperationResult loadLocalFile(const std::string &local_path,
                                        const std::string &destination) = 0;

  virtual OperationResult openFile(const std::string &path, const std::string &mode) = 0;
  virtual OperationResult closeFile(const std::string &path) = 0;
  virtual OperationResult readFile(const std::string &path, std::string *content) = 0;
  virtual OperationResult writeFile(const std::string &path, int position,
                                    const std::string &content) = 0;
  virtual OperationResult appendFile(const std::string &path, const std::string &content) = 0;

  virtual OperationResult chmod(const std::string &path, int mode) = 0;
  virtual OperationResult chgrp(const std::string &path, const std::string &group) = 0;
  virtual OperationResult listDirectory(std::vector<DirectoryEntryInfo> *entries) = 0;
  virtual OperationResult stat(const std::string &path, FileInfo *info) = 0;
  virtual OperationResult tree(const std::string &path, std::string *text) = 0;
  virtual OperationResult diskUsage(VolumeUsageInfo *usage) = 0;
  virtual OperationResult openFiles(std::vector<OpenFileInfo> *files) = 0;

  virtual OperationResult listUsers(std::vector<UserInfo> *users) = 0;
  virtual OperationResult addUser(const std::string &name, const std::string &password) = 0;
  virtual OperationResult deleteUser(const std::string &name) = 0;
  virtual OperationResult listGroups(std::vector<GroupInfo> *groups) = 0;
  virtual OperationResult addGroup(const std::string &name) = 0;
  virtual OperationResult addUserToGroup(const std::string &user, const std::string &group) = 0;

  virtual bool logEnabled() const = 0;
  virtual OperationResult toggleLog() = 0;
};

#endif
