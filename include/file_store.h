#ifndef FILE_STORE_H
#define FILE_STORE_H

#include "fs_types.h"

// 【模块定位】FileStore 是底层原始文件存储层。
// 它按 inode 编号和字节偏移 rawRead/rawWrite，不直接判断用户权限或 open 模式；
// 因此它可以被 copy/load/目录项写入等内部流程复用。
class FileStore {
 public:
  static FileStore &instance();

  // read/write 流程中的核心路径：偏移量 -> 逻辑块号 -> BlockMapper -> 物理块。
  int rawWrite(int index, int pos, int len, const char *buf);
  int rawRead(int index, int pos, int len, char *buf);
  // create 只分配并初始化 inode；目录项插入由 DirectoryStore 完成。
  int create(file_type type, const char *file_name, const char *owner_name);
  // truncate/remove 会通过 BlockMapper 回收数据块和多级索引块。
  bool truncate(int index, int length);
  bool remove(int index);

 private:
  FileStore() = default;
};

#endif
