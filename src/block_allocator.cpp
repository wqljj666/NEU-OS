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

  // 【验收讲解】这里使用的是成组链接空闲块管理，不是 FAT 链式表。
  // 超级块中只保存当前一组空闲块号，分配时从栈顶弹出一个块；
  // 回收时把释放的块压回栈。如果当前栈满，就把这一组空闲块信息
  // 写入被释放的块中，让它成为新的组长块。这样既避免超级块保存
  // 所有空闲块，又比单纯链表分配效率更高。
  for (int block_id = MAX_BLOCK_NUMBER - 1; block_id >= 1; --block_id) {
    release(block_id);
  }
}

int BlockAllocator::allocate() {
  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  int result = 0;

  // balloc 类似逻辑：写文件需要新数据块，或 BlockMapper 需要新索引块时，
  // 都从这里取一个空闲物理块。
  // 如果当前栈只剩组指针，就把该组块中的下一组空闲编号读回 superBlock.stack。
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

  // 正常情况下从栈顶弹出一个空闲块号；块号本身就是物理数据块编号。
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
  // bfree 类似逻辑：删除文件或截断文件时，把不再使用的物理块归还空闲栈。
  // 这里不区分“数据块”和“索引块”，因为二者在磁盘上
  // 都占一个 dataBlock，只是解释方式不同。
  super->stack[super->stack_num++] = block_id;

  while (super->stack_num >= DATA_BLOCK_STACK_CAPACITY) {
    // 当前组满了：把整组空闲编号写入 block_id 指向的空闲块，
    // superBlock.stack[0] 则保存这个组块号，形成下一次 allocate 可恢复的链。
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

  // 为了让 df/free 准确，这里模拟 allocate 的遍历过程，但只统计不修改磁盘。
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
