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


// 1.VirtualDisk 负责宿主机文件和模拟文件系统之间的连接。
VirtualDisk &VirtualDisk::instance() {
  static VirtualDisk disk;
  return disk;
}

// 2.对 MyFileSystem 文件加互斥锁。
// v3 的多终端设计是“命令级串行”：
// 多个进程可以同时 mount，但每条命令执行前都要拿 LOCK_EX。
// 这样比长期独占文件卷更适合演示多端协同，也避免两个终端同时修改
// superBlock、inode 位图、空闲块栈或目录项而破坏磁盘映像。
// 注意：这不是完整并行文件系统，而是以命令为粒度排队执行。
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
  // MyFileSystem 在宿主机看来只是普通文件；在本项目里，create 会把它
  // 截断/扩展成固定大小的虚拟磁盘，并通过 mmap 映射到 memory_。
  closeMapping();
  file_descriptor_ = ::open(file_name, O_CREAT | O_RDWR, 0b111111111);
  if (file_descriptor_ < 0) {
    fprintf(stderr, "格式化文件系统失败。");
    return false;
  }

  // format 会重建整个卷，因此这里拿住命令锁直到 VolumeManager::format()
  // 初始化完超级块、inode、用户表后再统一刷盘和解锁。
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
  // mount 不理解 inode 或目录，只负责打开宿主机文件、检查大小、建立 mmap 映射。
  // 文件卷格式是否兼容由 VolumeManager 根据 superBlock 再判断。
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

  // mmap 使用 MAP_SHARED，但仍主动 pread 一次，确保当前进程的内存映像
  // 从文件卷完整刷新。后续每条命令开始前也会重新刷新一次。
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

  // 命令开始前重新读入整个卷，保证这个终端能看见其它终端上一条命令的结果。
  // 课程设计数据规模较小，整卷刷新简单可靠，便于验收解释。
  assert(pread(file_descriptor_, memory_, DISK_SIZE, 0) == DISK_SIZE);
  return true;
}

void VirtualDisk::unlockCommand() {
  if (file_descriptor_ < 0 || !command_locked_) {
    return;
  }
  // 命令结束后整卷刷回文件，再释放锁；下一个终端获得锁后会读到最新状态。
  flushAll();
  flock(file_descriptor_, LOCK_UN);
  command_locked_ = false;
}

superBlock *VirtualDisk::superBlockAt() { return reinterpret_cast<superBlock *>(memory_); }

// 下面三个访问器体现虚拟卷布局：
// superBlock 在 0 号块，inode 区从 INODE_OFFSET 开始，
// dataBlock 区从 DATA_BLOCK_OFFSET 开始。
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

// 3总. flushAll 把整段虚拟磁盘内存写回宿主机文件。上面也有多个flush文件，表示相应块的写回。
// 这里使用 pwrite 显式刷盘，而不是只依赖 mmap 的延迟同步；这样每条命令结束后，
// 其它终端重新 pread 时一定能看到完整一致的 superBlock/inode/dataBlock 状态。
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
