#ifndef DIRECTORY_STORE_H
#define DIRECTORY_STORE_H

#include <string>
#include "fs_types.h"

// 【模块定位】DirectoryStore 只管理目录文件中的目录项数组。
// 目录本身也是 inode；目录内容不是文件数据文本，而是一组 dirEntry：
// 每项保存“文件名 -> inode号”。权限检查由 FileSystem/AccessControl 完成。
class DirectoryStore {
 public:
  static DirectoryStore &instance();

  // 查找目录项时可同时返回 entry_index，便于 delete/rename 清除或覆盖原目录项。
  int entryCount(int directory_inode) const;
  bool read(int directory_inode, int entry_index, dirEntry *entry) const;
  int find(int directory_inode, const char *name, int *entry_index = nullptr) const;
  std::string nameForInode(int directory_inode, int inode_id) const;

  // insert 优先复用删除留下的空槽；clear 只删除目录项，不一定释放 inode。
  dirEntry makeEntry(int inode_id, const char *name) const;
  bool write(int directory_inode, int entry_index, const dirEntry &entry);
  bool insert(int directory_inode, const dirEntry &entry, int *entry_index = nullptr);
  bool clear(int directory_inode, int entry_index);

 private:
  DirectoryStore() = default;
  void trimEmptyTail(int directory_inode);
};

#endif
