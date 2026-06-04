#include <string.h>
#include <algorithm>
#include "block_allocator.h"
#include "block_mapper.h"
#include "logging.h"
#include "virtual_disk.h"

namespace {

int indirectCapacity(int level) {
  int capacity = 1;
  for (int i = 1; i < level; ++i) {
    capacity *= INDEX_BLOCK_POINTERS;
  }
  return capacity;
}

bool isIndexBlockEmpty(int block_id) {
  if (block_id <= 0) {
    return true;
  }

  indexBlock *block = VirtualDisk::instance().indexBlockAt(block_id);
  for (int child : block->data_block) {
    if (child > 0) {
      return false;
    }
  }
  return true;
}

int allocateIndexBlock() {
  int block_id = BlockAllocator::instance().allocate();
  if (block_id <= 0) {
    return block_id;
  }

  indexBlock *block = VirtualDisk::instance().indexBlockAt(block_id);
  memset(block, 0, sizeof(indexBlock));
  VirtualDisk::instance().flushBlock(block_id);
  return block_id;
}

dataBlock *mapIndirect(int &root_block, int level, int logical_block, int *physical_block,
                       bool allocate) {
  if (physical_block == nullptr || level <= 0 || logical_block < 0) {
    return nullptr;
  }

  if (root_block <= 0) {
    if (!allocate) {
      return nullptr;
    }
    root_block = allocateIndexBlock();
    if (root_block <= 0) {
      return nullptr;
    }
  }

  VirtualDisk &disk = VirtualDisk::instance();
  indexBlock *block = disk.indexBlockAt(root_block);

  if (level == 1) {
    if (logical_block >= INDEX_BLOCK_POINTERS) {
      return nullptr;
    }
    if (block->data_block[logical_block] <= 0 && allocate) {
      block->data_block[logical_block] = BlockAllocator::instance().allocate();
      disk.flushBlock(root_block);
    }

    *physical_block = block->data_block[logical_block];
    return *physical_block <= 0 ? nullptr : disk.blockAt(*physical_block);
  }

  int child_capacity = indirectCapacity(level);
  int child_index = logical_block / child_capacity;
  int child_logical = logical_block % child_capacity;
  if (child_index < 0 || child_index >= INDEX_BLOCK_POINTERS) {
    return nullptr;
  }

  dataBlock *result =
      mapIndirect(block->data_block[child_index], level - 1, child_logical, physical_block, allocate);
  if (allocate) {
    disk.flushBlock(root_block);
  }
  return result;
}

void releaseBlockById(int &block_id) {
  if (block_id <= 0) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  memset(disk.blockAt(block_id), 0, BLOCK_SIZE);
  disk.flushBlock(block_id);
  BlockAllocator::instance().release(block_id);
  block_id = 0;
}

void releaseIndirect(int &root_block, int level, int logical_block) {
  if (root_block <= 0 || level <= 0 || logical_block < 0) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  indexBlock *block = disk.indexBlockAt(root_block);

  if (level == 1) {
    if (logical_block < INDEX_BLOCK_POINTERS) {
      releaseBlockById(block->data_block[logical_block]);
      disk.flushBlock(root_block);
    }
  } else {
    int child_capacity = indirectCapacity(level);
    int child_index = logical_block / child_capacity;
    int child_logical = logical_block % child_capacity;
    if (child_index >= 0 && child_index < INDEX_BLOCK_POINTERS) {
      releaseIndirect(block->data_block[child_index], level - 1, child_logical);
      disk.flushBlock(root_block);
    }
  }

  if (isIndexBlockEmpty(root_block)) {
    releaseBlockById(root_block);
  }
}

}  // namespace

BlockMapper &BlockMapper::instance() {
  static BlockMapper mapper;
  return mapper;
}

dataBlock *BlockMapper::get(inode *node, int logical_block, int *physical_block, bool allocate) {
  if (node == nullptr || physical_block == nullptr || logical_block < 0 ||
      logical_block >= MAX_FILE_BLOCKS) {
    return nullptr;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  *physical_block = 0;

  if (logical_block < DIRECT_INDEX_COUNT) {
    if (node->address[logical_block] <= 0 && allocate) {
      node->address[logical_block] = BlockAllocator::instance().allocate();
    }
    *physical_block = node->address[logical_block];
    return *physical_block <= 0 ? nullptr : disk.blockAt(*physical_block);
  }

  if (node->type == DIR_TYPE) {
    return nullptr;
  }

  int remaining = logical_block - DIRECT_INDEX_COUNT;
  if (remaining < SINGLE_INDIRECT_BLOCKS) {
    LOG("访问一级间接索引块%d\n", node->address[SINGLE_INDEX_SLOT]);
    return mapIndirect(node->address[SINGLE_INDEX_SLOT], 1, remaining, physical_block, allocate);
  }

  remaining -= SINGLE_INDIRECT_BLOCKS;
  if (remaining < DOUBLE_INDIRECT_BLOCKS) {
    LOG("访问二级间接索引块%d\n", node->address[DOUBLE_INDEX_SLOT]);
    return mapIndirect(node->address[DOUBLE_INDEX_SLOT], 2, remaining, physical_block, allocate);
  }

  remaining -= DOUBLE_INDIRECT_BLOCKS;
  LOG("访问三级间接索引块%d\n", node->address[TRIPLE_INDEX_SLOT]);
  return mapIndirect(node->address[TRIPLE_INDEX_SLOT], 3, remaining, physical_block, allocate);
}

void BlockMapper::releaseBlock(int &block_id) { releaseBlockById(block_id); }

void BlockMapper::releaseFrom(inode *node, int first_logical_block) {
  if (node == nullptr) {
    return;
  }

  int first = std::max(0, first_logical_block);
  for (int logical_block = first; logical_block < MAX_FILE_BLOCKS; ++logical_block) {
    if (logical_block < DIRECT_INDEX_COUNT) {
      releaseBlock(node->address[logical_block]);
      continue;
    }

    if (node->type == DIR_TYPE) {
      continue;
    }

    int remaining = logical_block - DIRECT_INDEX_COUNT;
    if (remaining < SINGLE_INDIRECT_BLOCKS) {
      releaseIndirect(node->address[SINGLE_INDEX_SLOT], 1, remaining);
      continue;
    }

    remaining -= SINGLE_INDIRECT_BLOCKS;
    if (remaining < DOUBLE_INDIRECT_BLOCKS) {
      releaseIndirect(node->address[DOUBLE_INDEX_SLOT], 2, remaining);
      continue;
    }

    remaining -= DOUBLE_INDIRECT_BLOCKS;
    releaseIndirect(node->address[TRIPLE_INDEX_SLOT], 3, remaining);
  }
}

void BlockMapper::releaseAll(inode *node) { releaseFrom(node, 0); }
