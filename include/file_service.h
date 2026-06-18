#ifndef FILE_SERVICE_H
#define FILE_SERVICE_H

// 【模块定位】FileService 是面向用户命令的文件读写服务层。
// 它位于 FileStore 之上，负责检查当前用户权限、文件是否已经 open、
// open 模式是否允许读/写，然后再调用底层 rawRead/rawWrite。
// 这里刻意不保存磁盘块细节：块分配和直接/间接索引由 FileStore/BlockMapper 处理；
// 也不模拟完整 fd 游标，偏移由 write/read 调用显式传入。
class FileService {
 public:
  static FileService &instance();

  // write/append/read 分别对应命令层的 write、append、read。
  // readEntry/writeEntry 用于把目录、用户表、组表当作定长记录数组读写。
  int write(int index, int pos, int len, const char *buf);
  int append(int index, int len, const char *buf);
  int read(int index, int pos, int len, char *buf);
  int readEntry(int index, int position, int size, char *buf);
  int writeEntry(int index, int position, int size, const char *buf);

 private:
  FileService() = default;
};

#endif
