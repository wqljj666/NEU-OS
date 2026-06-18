#include <string.h>
#include "inode_allocator.h"
#include "logging.h"
#include "virtual_disk.h"

InodeAllocator &InodeAllocator::instance() {
  static InodeAllocator allocator;
  return allocator;
}

void InodeAllocator::initialize() {
  superBlock *super = VirtualDisk::instance().superBlockAt();

  // inode 号用位图管理：bit=1 表示已占用，bit=0 表示空闲。
  // 格式化时清空整张表，再由 FileStore::create 逐个分配根目录和系统文件。
  memset(super->inode_bitmap, 0, sizeof(super->inode_bitmap));
  VirtualDisk::instance().flushSuperBlock();
}

int InodeAllocator::allocate() {
  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  // ialloc 类似逻辑：创建文件、目录、根目录、用户表、用户组表时分配 inode。
  // 空文件只需要 inode，不会立即占用数据块；写入内容时才由 BlockAllocator 分配块。
  // 从小到大扫描，便于验收时观察“删除后复用编号”的现象。
  // 0 号 inode 保留不用，合法对象从 1 开始。
  for (int inode_id = 1; inode_id < MAX_INODE_NUMBER; ++inode_id) {
    unsigned char &byte = super->inode_bitmap[inode_id / 8];
    unsigned char mask = static_cast<unsigned char>(1U << (inode_id % 8));
    if ((byte & mask) == 0) {
      byte |= mask;
      memset(disk.inodeAt(inode_id), 0, INODE_SIZE);
      disk.flushSuperBlock();
      disk.flushInode(inode_id);
      LOG("分配inode%d\n", inode_id);
      return inode_id;
    }
  }
  LOG("inode不足\n");
  return 0;
}

void InodeAllocator::release(int inode_id) {
  if (inode_id <= 0 || inode_id >= MAX_INODE_NUMBER) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  // ifree 类似逻辑：只有当某个 inode 的 link_count 已经归零，
  // FileStore::remove 才会调用这里清除位图位，下次分配即可复用该 inode 号。
  super->inode_bitmap[inode_id / 8] &=
      static_cast<unsigned char>(~static_cast<unsigned char>(1U << (inode_id % 8)));
  disk.flushSuperBlock();
  LOG("释放inode%d\n", inode_id);
}

int InodeAllocator::countUsed() const {
  const superBlock *super = VirtualDisk::instance().superBlockAt();
  int count = 0;
  // df/free 的 inode used/free 从位图实时统计，避免维护额外计数带来的不一致。
  for (int inode_id = 1; inode_id < MAX_INODE_NUMBER; ++inode_id) {
    if ((super->inode_bitmap[inode_id / 8] & (1U << (inode_id % 8))) != 0) {
      ++count;
    }
  }
  return count;
}

int AllocInode() { return InodeAllocator::instance().allocate(); }

void ReleaseInode(int inode_id) { InodeAllocator::instance().release(inode_id); }
