#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cassert>
#include "logging.h"
#include "virtual_disk.h"

VirtualDisk &VirtualDisk::instance() {
  static VirtualDisk disk;
  return disk;
}

static bool lockFileSystem(int file_descriptor, bool non_blocking) {
  int operation = LOCK_EX | (non_blocking ? LOCK_NB : 0);
  if (flock(file_descriptor, operation) == 0) {
    return true;
  }
  fprintf(stderr, "文件系统已被其他进程使用。\n");
  return false;
}

void VirtualDisk::closeMapping() {
  if (memory_ != nullptr && memory_ != MAP_FAILED) {
    munmap(memory_, DISK_SIZE);
  }
  memory_ = nullptr;

  if (file_descriptor_ >= 0) {
    if (command_locked_) {
      flock(file_descriptor_, LOCK_UN);
    }
    ::close(file_descriptor_);
  }
  file_descriptor_ = -1;
  command_locked_ = false;
}

bool VirtualDisk::close() {
  if (file_descriptor_ < 0 || memory_ == nullptr || memory_ == MAP_FAILED) {
    closeMapping();
    return true;
  }

  closeMapping();
  return true;
}

bool VirtualDisk::create(const char *file_name) {
  closeMapping();
  file_descriptor_ = ::open(file_name, O_CREAT | O_RDWR, 0b111111111);
  if (file_descriptor_ < 0) {
    fprintf(stderr, "格式化文件系统失败。");
    return false;
  }

  if (!lockFileSystem(file_descriptor_, false)) {
    closeMapping();
    return false;
  }
  command_locked_ = true;

  if (ftruncate(file_descriptor_, DISK_SIZE) < 0) {
    fprintf(stderr, "格式化文件系统失败。");
    closeMapping();
    return false;
  }

  memory_ =
      static_cast<char *>(mmap(nullptr, DISK_SIZE, PROT_WRITE | PROT_READ, MAP_SHARED,
                               file_descriptor_, 0));
  if (memory_ == MAP_FAILED) {
    fprintf(stderr, "格式化文件系统失败。");
    closeMapping();
    return false;
  }

  memset(memory_, 0, DISK_SIZE);
  return true;
}

MountResult VirtualDisk::mount(const char *file_name) {
  closeMapping();
  file_descriptor_ = ::open(file_name, O_CREAT | O_RDWR, 0b111111111);
  if (file_descriptor_ < 0) {
    fprintf(stderr, "文件系统打开失败。");
    return MountResult::Error;
  }

  struct stat status {};
  if (fstat(file_descriptor_, &status) < 0) {
    fprintf(stderr, "文件系统打开失败。");
    closeMapping();
    return MountResult::Error;
  }
  if (status.st_size != DISK_SIZE) {
    closeMapping();
    return MountResult::NeedsFormat;
  }

  memory_ = static_cast<char *>(
      mmap(nullptr, status.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, file_descriptor_, 0));
  if (memory_ == MAP_FAILED) {
    fprintf(stderr, "文件系统打开失败。");
    closeMapping();
    return MountResult::Error;
  }

  assert(pread(file_descriptor_, memory_, DISK_SIZE, 0) == DISK_SIZE);
  return MountResult::Mounted;
}

bool VirtualDisk::lockCommand() {
  if (file_descriptor_ < 0 || memory_ == nullptr || memory_ == MAP_FAILED) {
    return false;
  }
  if (command_locked_) {
    return true;
  }
  if (!lockFileSystem(file_descriptor_, false)) {
    return false;
  }
  command_locked_ = true;
  assert(pread(file_descriptor_, memory_, DISK_SIZE, 0) == DISK_SIZE);
  return true;
}

void VirtualDisk::unlockCommand() {
  if (file_descriptor_ < 0 || !command_locked_) {
    return;
  }
  flushAll();
  flock(file_descriptor_, LOCK_UN);
  command_locked_ = false;
}

superBlock *VirtualDisk::superBlockAt() { return reinterpret_cast<superBlock *>(memory_); }

inode *VirtualDisk::inodeAt(int index) {
  return reinterpret_cast<inode *>(memory_ + INODE_OFFSET + INODE_SIZE * index);
}

dataBlock *VirtualDisk::blockAt(int index) {
  return reinterpret_cast<dataBlock *>(memory_ + DATA_BLOCK_OFFSET + BLOCK_SIZE * index);
}

indexBlock *VirtualDisk::indexBlockAt(int index) {
  return reinterpret_cast<indexBlock *>(blockAt(index));
}

void VirtualDisk::flushBlock(int index) {
  LOG("刷新块[%d]\n", index);
  assert(pwrite(file_descriptor_, blockAt(index), BLOCK_SIZE,
                DATA_BLOCK_OFFSET + BLOCK_SIZE * index) == BLOCK_SIZE);
}

void VirtualDisk::flushInode(int index) {
  LOG("刷新inode[%d]\n", index);
  assert(pwrite(file_descriptor_, inodeAt(index), INODE_SIZE, INODE_OFFSET + INODE_SIZE * index) ==
         INODE_SIZE);
}

void VirtualDisk::flushSuperBlock() {
  assert(pwrite(file_descriptor_, superBlockAt(), BLOCK_SIZE, 0) == BLOCK_SIZE);
}

void VirtualDisk::flushAll() { assert(pwrite(file_descriptor_, memory_, DISK_SIZE, 0) == DISK_SIZE); }

bool VirtualDisk::logEnabled() const { return log_enabled_; }

void VirtualDisk::setLogEnabled(bool enabled) { log_enabled_ = enabled; }

bool VirtualDisk::toggleLog() {
  log_enabled_ = !log_enabled_;
  return log_enabled_;
}

superBlock *GetSuperBlock() { return VirtualDisk::instance().superBlockAt(); }
inode *GetInode(int index) { return VirtualDisk::instance().inodeAt(index); }
dataBlock *GetBlock(int index) { return VirtualDisk::instance().blockAt(index); }
indexBlock *GetIndexBlock(int index) { return VirtualDisk::instance().indexBlockAt(index); }
void PutBlock(int index, bool write) {
  if (write) {
    VirtualDisk::instance().flushBlock(index);
  }
}
void PutInode(int index, bool write) {
  if (write) {
    VirtualDisk::instance().flushInode(index);
  }
}
void PutSuperBlock(bool write) {
  if (write) {
    VirtualDisk::instance().flushSuperBlock();
  }
}
bool IsLogEnabled() { return VirtualDisk::instance().logEnabled(); }
void SetLogEnabled(bool enabled) { VirtualDisk::instance().setLogEnabled(enabled); }
bool ToggleLog() { return VirtualDisk::instance().toggleLog(); }
