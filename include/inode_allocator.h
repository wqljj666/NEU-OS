#ifndef INODE_ALLOCATOR_H
#define INODE_ALLOCATOR_H

class InodeAllocator {
 public:
  static InodeAllocator &instance();

  void initialize();
  int allocate();
  void release(int inode_id);
  int countUsed() const;

 private:
  InodeAllocator() = default;
};

#endif
