#ifndef BLOCK_MAPPER_H
#define BLOCK_MAPPER_H

#include "fs_types.h"

class BlockMapper {
 public:
  static BlockMapper &instance();

  dataBlock *get(inode *node, int logical_block, int *physical_block, bool allocate);
  void releaseFrom(inode *node, int first_logical_block);
  void releaseAll(inode *node);

 private:
  BlockMapper() = default;

  void releaseBlock(int &block_id);
};

#endif
