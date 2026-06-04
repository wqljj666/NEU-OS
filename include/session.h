#ifndef SESSION_H
#define SESSION_H

#include <map>
#include <vector>
#include "client/filesystem_models.h"
#include "fs_types.h"

class Session {
 public:
  static Session &instance();

  void reset(int root_inode, int user_table_inode);

  int currentDirectory() const;
  void setCurrentDirectory(int inode_id);

  bool isOpen(int inode_id) const;
  bool canRead(int inode_id) const;
  bool canWrite(int inode_id) const;
  void openFile(int inode_id, int mode);
  void closeFile(int inode_id);
  std::vector<OpenFileInfo> openFiles() const;

  const userEntry &currentUser() const;
  void setCurrentUser(const userEntry &user);

 private:
  Session() = default;

  int current_directory_ = -1;
  std::map<int, int> open_files_;
  userEntry current_user_{};
};

#endif
