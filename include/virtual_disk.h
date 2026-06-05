#ifndef VIRTUAL_DISK_H
#define VIRTUAL_DISK_H

#include "fs_types.h"

enum class MountResult {
  Mounted,
  NeedsFormat,
  Error,
};

class VirtualDisk {
 public:
  static VirtualDisk &instance();

  bool close();
  bool create(const char *file_name);
  MountResult mount(const char *file_name);
  bool lockCommand();
  void unlockCommand();

  superBlock *superBlockAt();
  inode *inodeAt(int index);
  dataBlock *blockAt(int index);
  indexBlock *indexBlockAt(int index);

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

  int file_descriptor_ = -1;
  char *memory_ = nullptr;
  bool log_enabled_ = false;
  bool command_locked_ = false;
};

#endif
