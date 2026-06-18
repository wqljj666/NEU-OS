#include <string.h>
#include <algorithm>
#include "block_allocator.h"
#include "block_mapper.h"
#include "logging.h"
#include "virtual_disk.h"

// 【模块定位】BlockMapper 是从“文件逻辑块号”到“虚拟磁盘物理块号”的翻译器。
// 上层 FileStore 只传入 logical_block，不需要知道这个块落在直接索引、
// 一级间接、二级间接还是三级间接。
//
// 注意：这里不是 FAT 表链式结构。FAT 记录“当前块 -> 下一块”，
// 本项目使用 inode.address[] 和 indexBlock 数组记录“逻辑块 -> 物理块”的索引。
namespace {

int indirectCapacity(int level) {
  // level 表示当前索引树层数：
  // level=1 时每个条目直接指向数据块；level=2 时每个条目覆盖一个一级索引块；
  // level=3 时每个条目覆盖一个二级索引子树。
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
  // 索引块也来自普通数据块空闲池，分配后清零，避免旧编号残留。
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

  // root_block 按引用传入，因为首次写入某个间接区间时，需要把新分配的
  // 索引块号回填到 inode.address 或上级 indexBlock 条目中。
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
    // 一级间接：indexBlock.data_block[i] 直接保存物理数据块编号。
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

  // 二/三级间接：先定位下一级索引块，再递归处理剩余逻辑块号。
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
  // 回收前清零块内容，既方便调试，也避免之后复用时读到旧数据。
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
    // 释放一级间接下的某个数据块。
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

  // 子块释放后，如果当前索引块已经没有任何有效指针，就连索引块本身也回收。
  // 这正是大文件删除后 df 能回落的关键。
  if (isIndexBlockEmpty(root_block)) {
    releaseBlockById(root_block);
  }
}

}  // namespace

BlockMapper &BlockMapper::instance() {
  static BlockMapper mapper;
  return mapper;
}

// 【验收讲解】BlockMapper 封装了 UNIX-like 文件系统的多级索引。
// FileStore 读写文件时传入的是逻辑块号，例如“文件中的第 0 块、第 1 块”；
// BlockMapper 负责根据 inode.address[] 找到真正的数据块号。
// 小文件优先使用直接块，大文件再逐步使用一级、二级、三级间接索引。
//
// allocate=false：读文件路径。如果逻辑块没有映射到物理块，说明该位置尚未分配，
// 上层会把它按稀疏文件的 0 字节区域处理。
// allocate=true：写文件路径。如果逻辑块没有物理块，需要按需分配数据块，
// 必要时还会先分配一级/二级/三级索引块。
dataBlock *BlockMapper::get(inode *node, int logical_block, int *physical_block, bool allocate) {
  if (node == nullptr || physical_block == nullptr || logical_block < 0 ||
      logical_block >= MAX_FILE_BLOCKS) {
    return nullptr;
  }

  VirtualDisk &disk = VirtualDisk::instance();
  *physical_block = 0;

  if (logical_block < DIRECT_INDEX_COUNT) {
    // 直接索引区：逻辑块号直接对应 inode.address[0..6]。
    if (node->address[logical_block] <= 0 && allocate) {
      node->address[logical_block] = BlockAllocator::instance().allocate();
    }
    *physical_block = node->address[logical_block];
    return *physical_block <= 0 ? nullptr : disk.blockAt(*physical_block);
  }

  if (node->type == DIR_TYPE) {
    // 目录为了控制复杂度只使用直接块；普通文件才进入间接索引。
    return nullptr;
  }

  int remaining = logical_block - DIRECT_INDEX_COUNT;
  if (remaining < SINGLE_INDIRECT_BLOCKS) {
    // 一级间接区：inode.address[7] 指向一个 indexBlock，
    // indexBlock 中每个 int 条目再指向一个真正的数据块。
    LOG("访问一级间接索引块%d\n", node->address[SINGLE_INDEX_SLOT]);
    return mapIndirect(node->address[SINGLE_INDEX_SLOT], 1, remaining, physical_block, allocate);
  }

  remaining -= SINGLE_INDIRECT_BLOCKS;
  if (remaining < DOUBLE_INDIRECT_BLOCKS) {
    // 二级间接区：inode.address[8] 指向二级索引根，
    // 根索引块中的条目指向一级索引块，一级索引块再指向数据块。
    LOG("访问二级间接索引块%d\n", node->address[DOUBLE_INDEX_SLOT]);
    return mapIndirect(node->address[DOUBLE_INDEX_SLOT], 2, remaining, physical_block, allocate);
  }

  remaining -= DOUBLE_INDIRECT_BLOCKS;
  // 三级间接区保留完整结构，当前 50MB 虚拟卷通常不会真正用满到这里，
  // 但代码路径保持完整，便于说明可扩展的 UNIX-like 混合索引。
  LOG("访问三级间接索引块%d\n", node->address[TRIPLE_INDEX_SLOT]);
  return mapIndirect(node->address[TRIPLE_INDEX_SLOT], 3, remaining, physical_block, allocate);
}

void BlockMapper::releaseBlock(int &block_id) { releaseBlockById(block_id); }

void BlockMapper::releaseFrom(inode *node, int first_logical_block) {
  if (node == nullptr) {
    return;
  }

  // truncate/delete 共用这条释放路径：从指定逻辑块开始，一直释放到文件最大范围。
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
