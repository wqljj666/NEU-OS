#ifndef INODE_ALLOCATOR_H
#define INODE_ALLOCATOR_H

// 【模块定位】InodeAllocator 管理 inode 编号。
// inode 和数据块分开管理：空文件/空目录只需要 inode；真正写入内容时才分配数据块。
// 这里的 allocate/release 分别对应类 UNIX 文件系统中的 ialloc/ifree 思想。
class InodeAllocator {
 public:
  static InodeAllocator &instance();

  void initialize();             // format 时清空 inode 位图。
  int allocate();                // 创建文件、目录、用户表等对象时分配 inode。
  void release(int inode_id);    // 最后一个硬链接删除后释放 inode 号。
  int countUsed() const;

 private:
  InodeAllocator() = default;
};

#endif
