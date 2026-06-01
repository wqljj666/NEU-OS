#include <string.h>
#include <algorithm>
#include "block_allocator.h"
#include "block_mapper.h"
#include "logging.h"
#include "virtual_disk.h"

BlockMapper &BlockMapper::instance() {
  static BlockMapper mapper;
  return mapper;
}

dataBlock *BlockMapper::get(inode *node, int logical_block, int *physical_block, bool allocate) {
  if (node == nullptr || physical_block == nullptr || logical_block < 0) {
    return nullptr;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  BlockAllocator &allocator = BlockAllocator::instance();
  *physical_block = 0;

  if (logical_block < MAX_FIRST_INDEX) {
    if (node->first_index[logical_block] <= 0 && allocate) {
      node->first_index[logical_block] = allocator.allocate();
    }
    *physical_block = node->first_index[logical_block];
    return *physical_block <= 0 ? nullptr : disk.blockAt(*physical_block);
  }

  if (node->type == DIR_TYPE) {
    return nullptr;
  }

  int second_offset = logical_block - MAX_FIRST_INDEX;
  if (second_offset < 0 || second_offset >= MAX_SECOND_INDEX) {
    return nullptr;
  }

  if (node->second_index <= 0) {
    if (!allocate) {
      return nullptr;
    }
    node->second_index = allocator.allocate();
    if (node->second_index <= 0) {
      return nullptr;
    }
  }

  LOG("访问二级索引块%d\n", node->second_index);
  indexBlock *second = disk.indexBlockAt(node->second_index);
  if (second->data_block[second_offset] <= 0 && allocate) {
    second->data_block[second_offset] = allocator.allocate();
  }
  *physical_block = second->data_block[second_offset];
  return *physical_block <= 0 ? nullptr : disk.blockAt(*physical_block);
}

void BlockMapper::releaseBlock(int &block_id) {
  if (block_id <= 0) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  memset(disk.blockAt(block_id), 0, BLOCK_SIZE);
  disk.flushBlock(block_id);
  BlockAllocator::instance().release(block_id);
  block_id = 0;
}

void BlockMapper::releaseFrom(inode *node, int first_logical_block) {
  if (node == nullptr) {
    return;
  }

  int first_direct = std::max(0, first_logical_block);
  for (int i = first_direct; i < MAX_FIRST_INDEX; ++i) {
    releaseBlock(node->first_index[i]);
  }

  if (node->type == DIR_TYPE || node->second_index <= 0) {
    return;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  indexBlock *second = disk.indexBlockAt(node->second_index);
  int first_second = std::max(0, first_logical_block - MAX_FIRST_INDEX);
  for (int i = first_second; i < MAX_SECOND_INDEX; ++i) {
    releaseBlock(second->data_block[i]);
  }

  for (int block_id : second->data_block) {
    if (block_id > 0) {
      disk.flushBlock(node->second_index);
      return;
    }
  }

  releaseBlock(node->second_index);
}

void BlockMapper::releaseAll(inode *node) { releaseFrom(node, 0); }
