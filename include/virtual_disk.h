#ifndef VIRTUAL_DISK_H
#define VIRTUAL_DISK_H

#include "fs_types.h"

enum class MountResult {
  Mounted,
  NeedsFormat,
  Error,
};

// 【模块定位】VirtualDisk 是虚拟磁盘适配层。
// 它只负责把宿主机文件 MyFileSystem 映射成一段内存，并提供 superBlock、
// inode 区、dataBlock 区的地址访问和刷盘能力；它不理解路径、目录、权限语义。
// 多终端协同时，它通过 flock 做“命令级排他锁”，保证每条命令串行修改磁盘结构。
class VirtualDisk {
 public:
  static VirtualDisk &instance();

  // create 用于 format：创建/截断宿主机文件，并清空整个虚拟磁盘空间。
  bool close();
  bool create(const char *file_name);
  // mount 用于选择 N 打开已有卷：映射 MyFileSystem 并恢复已有 superBlock/inode/dataBlock。
  MountResult mount(const char *file_name);
  // 每条命令执行前加锁并刷新内存映像，执行后 flushAll 并解锁。
  bool lockCommand();
  void unlockCommand();

  // 这些访问器体现磁盘布局，调用者通过编号定位元数据或数据块。
  superBlock *superBlockAt();
  inode *inodeAt(int index);
  dataBlock *blockAt(int index);
  indexBlock *indexBlockAt(int index);

  // flush* 将内存中的局部修改写回宿主机文件，保证退出或另一终端读取时可见。
  void flushBlock(int index);
  void flushInode(int index);
  void flushSuperBlock();
  void flushAll();

  bool logEnabled() const;
  void setLogEnabled(bool enabled);
  bool toggleLog();

 private:
  VirtualDisk() = default;
  void closeMapping();

  // file_descriptor_ 是宿主机文件 fd；memory_ 是 mmap 后的虚拟磁盘起始地址。
  int file_descriptor_ = -1;
  char *memory_ = nullptr;
  bool log_enabled_ = false;
  // command_locked_ 防止同一进程重复加锁/解锁，也用于 close 时兜底释放 flock。
  bool command_locked_ = false;
};

#endif
