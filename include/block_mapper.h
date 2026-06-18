#ifndef BLOCK_MAPPER_H
#define BLOCK_MAPPER_H

#include "fs_types.h"

// 【模块定位】BlockMapper 是混合索引结构的核心。
// 上层 FileStore 只关心“文件第 logical_block 个逻辑块”，BlockMapper 负责把它
// 映射到虚拟磁盘中的物理块号，并在写入时按需分配直接块或间接索引块。
//
// 注意：这是 UNIX-like inode 混合索引，不是 FAT 表。
// inode.address[0..6] 是直接块，address[7]/[8]/[9] 分别是一级/二级/三级间接索引。
class BlockMapper {
 public:
  static BlockMapper &instance();

  // allocate=false 用于读：找不到物理块说明该逻辑块未分配，常见于稀疏文件。
  // allocate=true 用于写：必要时分配数据块和中间索引块。
  dataBlock *get(inode *node, int logical_block, int *physical_block, bool allocate);
  // truncate/delete 时从某个逻辑块开始释放，递归回收直接块和多级索引块。
  void releaseFrom(inode *node, int first_logical_block);
  void releaseAll(inode *node);

 private:
  BlockMapper() = default;

  void releaseBlock(int &block_id);
};

#endif
