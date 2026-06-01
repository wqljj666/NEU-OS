#include <string.h>
#include "block_allocator.h"
#include "logging.h"
#include "virtual_disk.h"

BlockAllocator &BlockAllocator::instance() {
  static BlockAllocator allocator;
  return allocator;
}

void BlockAllocator::initialize() {
  superBlock *super = VirtualDisk::instance().superBlockAt();
  super->stack_num = 1;
  super->stack[0] = 0;
  for (int block_id = MAX_BLOCK_NUMBER - 1; block_id >= 1; --block_id) {
    release(block_id);
  }
}

int BlockAllocator::allocate() {
  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  int result = 0;

  while (super->stack_num <= 1 && super->stack[0] != 0) {
    int block_id = super->stack[0];
    if (block_id <= 0 || block_id >= MAX_BLOCK_NUMBER) {
      break;
    }

    freeBlock *group = reinterpret_cast<freeBlock *>(disk.blockAt(block_id));
    super->stack_num = group->stack_num;
    memcpy(super->stack, group->stack, sizeof(super->stack));

    if (super->stack[0] >= MAX_BLOCK_NUMBER) {
      super->stack_num = 0;
    }
  }

  if (super->stack_num > 1 || (super->stack[0] > 0 && super->stack[0] < MAX_BLOCK_NUMBER)) {
    result = super->stack[--super->stack_num];
    LOG("分配块%d\n", result);
  } else {
    LOG("块不足\n");
  }

  disk.flushSuperBlock();
  if (result > 0) {
    memset(disk.blockAt(result), 0, BLOCK_SIZE);
    disk.flushBlock(result);
  }
  return result >= MAX_BLOCK_NUMBER || result <= 0 ? 0 : result;
}

void BlockAllocator::release(int block_id) {
  if (block_id <= 0 || block_id >= MAX_BLOCK_NUMBER) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  super->stack[super->stack_num++] = block_id;

  while (super->stack_num >= DATA_BLOCK_STACK_CAPACITY) {
    freeBlock *group = reinterpret_cast<freeBlock *>(disk.blockAt(block_id));
    memset(group, 0, BLOCK_SIZE);
    group->stack_num = super->stack_num;
    memcpy(group->stack, super->stack, sizeof(super->stack));
    super->stack[0] = block_id;
    super->stack_num = 1;
    disk.flushBlock(block_id);
  }

  disk.flushSuperBlock();
  LOG("释放块%d\n", block_id);
}

int BlockAllocator::countFree() const {
  VirtualDisk &disk = VirtualDisk::instance();
  const superBlock *super = disk.superBlockAt();
  int stack_num = super->stack_num;
  int stack[DATA_BLOCK_STACK_CAPACITY];
  memcpy(stack, super->stack, sizeof(stack));
  int count = 0;

  for (int guard = 0; guard < MAX_BLOCK_NUMBER; ++guard) {
    while (stack_num <= 1 && stack[0] != 0) {
      int block_id = stack[0];
      if (block_id <= 0 || block_id >= MAX_BLOCK_NUMBER) {
        return count;
      }

      const freeBlock *group = reinterpret_cast<const freeBlock *>(disk.blockAt(block_id));
      stack_num = group->stack_num;
      memcpy(stack, group->stack, sizeof(stack));

      if (stack[0] >= MAX_BLOCK_NUMBER) {
        stack_num = 0;
      }
    }

    if (stack_num > 1 || (stack[0] > 0 && stack[0] < MAX_BLOCK_NUMBER)) {
      int result = stack[--stack_num];
      if (result <= 0 || result >= MAX_BLOCK_NUMBER) {
        return count;
      }
      ++count;
    } else {
      return count;
    }
  }
  return count;
}

int AllocDataBlock() { return BlockAllocator::instance().allocate(); }

void ReleaseDataBlock(int block_id) { BlockAllocator::instance().release(block_id); }
