#include <stdio.h>
#include "access_control.h"
#include "file_service.h"
#include "file_store.h"
#include "fs_types.h"
#include "session.h"
#include "virtual_disk.h"

// 【模块定位】FileService 位于用户命令和 FileStore 之间。面向用户命令的读写保护层
// 负责检查：
// 1. inode 是否有效
// 2. 当前用户是否有权限
// 3. 文件是否已打开
// 4. 打开模式是否允许
// 5. pos/len 是否合理

// 它体现“打开文件表 + 权限控制”的课程设计要求：
// 文件必须先 open 到当前 Session，且 open 模式和 inode 权限都允许，才能读写。
// 【答辩可讲】FileService 负责“能不能读写”，FileStore 负责“怎么读写数据块”。
FileService &FileService::instance() {
  static FileService service;
  return service;
}

// FileService 是用户可见 IO 的保护层：先检查 UNIX-like 权限和 Session 打开模式，
// 再调用 FileStore 执行真正的字节流读写。USER_TYPE 是用户/组元数据文件，
// 初始化和用户管理需要内部访问，因此跳过普通文件的打开表限制。



//1.【】write（）
//
int FileService::write(int index, int pos, int len, const char *buf) {
  // 【验收讲解】write 流程：

  if (index <= 0) {
    return 0;
  }

  // 1. 检查 inode 是否有效；
  // 2. 检查当前用户是否具备写权限；
  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type != USER_TYPE && !AccessControl::instance().canWrite(index)) {
    // 普通文件先检查 inode.mode 中的写权限；USER_TYPE 是内部元数据文件，允许系统内部维护。
    fprintf(stderr, "无权限\n");
    return 0;
  }

   // 3. 检查文件是否已经 open；
  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    // 用户文件必须先 open。open 状态存放在当前 Session，另一个终端的 open 不算本终端已打开。
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

    // 4. 检查 open 模式是否包含写；
  if (node->type == FILE_TYPE && !Session::instance().canWrite(index)) {
    // 即使文件已打开，也要看当时是以 r、w 还是 rw 模式打开。
    fprintf(stderr, "文件未以写模式打开\n");
    return 0;
  }

  // 5. 检查 pos / len
  if (pos < 0 || len <= 0) {
    fprintf(stderr, "写入小于等于0，无效写入\n");
    return 0;
  }

  if (pos >= MAX_FILE_SIZE || len > MAX_FILE_SIZE - pos) {
    // 这里提示会截断到当前文件系统支持的最大文件范围，真正截断在 FileStore::rawWrite 中完成。
    fprintf(stderr, "文件过大，将被截断\n");
  }

  // 权限、打开状态和边界都通过后，才进入底层字节流写入。
  //6.把偏移和内容交给 FileStore，最终由 BlockMapper 分配/定位物理块。
  return FileStore::instance().rawWrite(index, pos, len, buf);
}


//append()
//
int FileService::append(int index, int len, const char *buf) {
  // 【验收讲解】append 不重新实现写入逻辑。
  // 它把写入位置设置为当前 inode.length，也就是文件末尾，然后复用 write 的检查和底层写入。
  if (index <= 0) {
    return 0;
  }

  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().canWrite(index)) {
    fprintf(stderr, "文件未以写模式打开\n");
    return 0;
  }

  // append 本质是把写入位置设为 inode.length，即文件末尾；
  // 随后仍复用 write 的权限、打开模式和边界检查。
  //【】从文件当前长度 node->length 的位置开始写
  return write(index, node->length, len, buf);
}


int FileService::read(int index, int pos, int len, char *buf) {
  // 【验收讲解】read 流程：

  if (index <= 0) {
    return 0;
  }

  // 1. 检查 inode 是否有效；
  // 2. 检查当前用户是否具备读权限；
  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type != USER_TYPE && !AccessControl::instance().canRead(index)) {
    // 读权限同样来自 inode.mode，根据 owner/group/other 选择对应权限位。
    fprintf(stderr, "无权限\n");
    return 0;
  }

    // 3. 检查文件是否已经 open；
  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    // read 必须依赖当前 Session 的打开表；这正是 open/read/close 生命周期的体现。
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

  // 4. 检查 open 模式是否包含读；
  if (node->type == FILE_TYPE && !Session::instance().canRead(index)) {
    // 以 w 模式打开的文件不能 read，和 UNIX 中打开模式限制类似。
    fprintf(stderr, "文件未以读模式打开\n");
    return 0;
  }

  //5.检查 pos / len
  if (pos < 0 || len <= 0) {
    fprintf(stderr, "读取小于等于0，无效读取\n");
    return 0;
  }

  if (pos >= MAX_FILE_SIZE || len > MAX_FILE_SIZE - pos) {
    fprintf(stderr, "文件过大，读取将被截断\n");
  }

  // 到这里说明“允许读”。接下来 FileStore 根据偏移量找到逻辑块和物理块。
  //6. 交给 FileStore 根据偏移计算逻辑块，再通过 BlockMapper 找物理块。
  return FileStore::instance().rawRead(index, pos, len, buf);
}


//【】readEntry/writeEntry 是把文件按定长记录处理，
//目录项、用户表、用户组表都可以复用这个思想。
int FileService::readEntry(int index, int position, int size, char *buf) {
  // 把文件解释成定长记录数组，供目录项、用户表、用户组表复用。
  // position 是第几个记录，size 是每条记录大小；换算成字节偏移后走普通 read。
  return read(index, position * size, size, buf);
}

int FileService::writeEntry(int index, int position, int size, const char *buf) {
  // writeEntry 与 readEntry 对称，用于修改目录项或用户/组记录。
  return write(index, position * size, size, buf);
}

int Write(int index, int pos, int len, const char *buf) {
  return FileService::instance().write(index, pos, len, buf);
}

int Append(int index, int len, const char *buf) {
  return FileService::instance().append(index, len, buf);
}

int Read(int index, int pos, int len, char *buf) {
  return FileService::instance().read(index, pos, len, buf);
}

int ReadEntry(int index, int position, int size, char *buf) {
  return FileService::instance().readEntry(index, position, size, buf);
}

int WriteEntry(int index, int position, int size, const char *buf) {
  return FileService::instance().writeEntry(index, position, size, buf);
}

bool CanReadFile(int index) { return AccessControl::instance().canRead(index); }

bool CanWriteFile(int index) { return AccessControl::instance().canWrite(index); }

bool CanExecuteFile(int index) { return AccessControl::instance().canExecute(index); }
