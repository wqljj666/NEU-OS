#ifndef BLOCK_ALLOCATOR_H
#define BLOCK_ALLOCATOR_H

class BlockAllocator {
 public:
  static BlockAllocator &instance();

  void initialize();
  int allocate();
  void release(int block_id);
  int countFree() const;

 private:
  BlockAllocator() = default;
};

#endif
