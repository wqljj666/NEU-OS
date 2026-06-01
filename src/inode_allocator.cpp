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
  memset(super->inode_bitmap, 0, sizeof(super->inode_bitmap));
  VirtualDisk::instance().flushSuperBlock();
}

int InodeAllocator::allocate() {
  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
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
  super->inode_bitmap[inode_id / 8] &=
      static_cast<unsigned char>(~static_cast<unsigned char>(1U << (inode_id % 8)));
  disk.flushSuperBlock();
  LOG("释放inode%d\n", inode_id);
}

int InodeAllocator::countUsed() const {
  const superBlock *super = VirtualDisk::instance().superBlockAt();
  int count = 0;
  for (int inode_id = 1; inode_id < MAX_INODE_NUMBER; ++inode_id) {
    if ((super->inode_bitmap[inode_id / 8] & (1U << (inode_id % 8))) != 0) {
      ++count;
    }
  }
  return count;
}

int AllocInode() { return InodeAllocator::instance().allocate(); }

void ReleaseInode(int inode_id) { InodeAllocator::instance().release(inode_id); }
