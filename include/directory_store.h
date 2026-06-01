#ifndef DIRECTORY_STORE_H
#define DIRECTORY_STORE_H

#include <string>
#include "fs_types.h"

class DirectoryStore {
 public:
  static DirectoryStore &instance();

  int entryCount(int directory_inode) const;
  bool read(int directory_inode, int entry_index, dirEntry *entry) const;
  int find(int directory_inode, const char *name, int *entry_index = nullptr) const;
  std::string nameForInode(int directory_inode, int inode_id) const;

  dirEntry makeEntry(int inode_id, const char *name) const;
  bool write(int directory_inode, int entry_index, const dirEntry &entry);
  bool insert(int directory_inode, const dirEntry &entry, int *entry_index = nullptr);
  bool clear(int directory_inode, int entry_index);

 private:
  DirectoryStore() = default;
  void trimEmptyTail(int directory_inode);
};

#endif
