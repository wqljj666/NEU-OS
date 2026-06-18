#ifndef BLOCK_ALLOCATOR_H
#define BLOCK_ALLOCATOR_H

// 【模块定位】BlockAllocator 管理数据块编号，负责 balloc/bfree 类似逻辑。
// 本项目不是 FAT 链式分配：FAT 依赖表记录“当前块 -> 下一块”，
// 这里使用 superBlock 中的空闲块栈和成组链接法管理空闲块。
// 普通数据块和索引块都来自同一个空闲块池，因为它们在磁盘上大小相同。
class BlockAllocator {
 public:
  static BlockAllocator &instance();

  void initialize();
  int allocate();              // 写文件或创建索引块时取一个空闲物理块。
  void release(int block_id);  // 删除/截断文件时把物理块归还空闲栈。
  int countFree() const;

 private:
  BlockAllocator() = default;
};

#endif
