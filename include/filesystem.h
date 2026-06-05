#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <string>
#include <vector>
#include "client/filesystem_models.h"

class FileSystem {
 public:
  static FileSystem &instance();

  bool createFile(const std::string &path, const std::string &initial_content = "");
  bool createDirectory(const std::string &path);
  bool deleteFile(const std::string &path);
  bool deleteDirectory(const std::string &path);
  bool changeDirectory(const std::string &path);
  void listDirectory();
  bool listDirectoryEntries(std::vector<DirectoryEntryInfo> *entries) const;
  bool printTree(const std::string &path = "");
  bool treeText(const std::string &path, std::string *text) const;

  int inodeForPath(const std::string &path, int *entry_index = nullptr,
                   int *parent_inode = nullptr) const;
  bool readDirectory(int inode_id, int *length, int *files) const;
  bool changeToDirectory(const std::string &path);
  bool changeToParentDirectory();

  int openFile(const std::string &path, const std::string &mode = "rw");
  bool closeFile(const std::string &path);
  bool appendFile(const std::string &path, const std::string &content);
  bool writeFile(const std::string &path, int position, const std::string &content);
  void readFile(const std::string &path);
  bool readFileContent(const std::string &path, std::string *content);

  bool rename(const std::string &source, const std::string &destination);
  bool link(const std::string &source, const std::string &destination);
  bool copy(const std::string &source, const std::string &destination_directory);
  bool move(const std::string &source, const std::string &destination_directory);
  bool load(const std::string &local_path, const std::string &destination);

  bool chmod(const std::string &path, int mode);
  bool chgrp(const std::string &path, const std::string &group);
  bool stat(const std::string &path);
  bool statInfo(const std::string &path, FileInfo *info);
  void showDiskUsage();

  std::string currentDirectoryName() const;
  std::string currentPath() const;

 private:
  FileSystem() = default;

  void initializeCurrentDirectory() const;
  bool requireDirectoryAccess(int inode_id, int access, bool report = true) const;
  bool validateDirectoryTree(int inode_id) const;
  bool removeDirectoryContents(int inode_id);
};

#endif
