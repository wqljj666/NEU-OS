#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <string>

// 【模块定位】FileSystem 是整个模拟文件系统的业务编排层。
// 它本身不直接读写磁盘字节，而是把用户命令转化为：
// PathResolver 路径解析、DirectoryStore 目录项维护、FileStore/FileService 文件读写、
// AccessControl 权限判断以及 VolumeManager 空间统计等模块调用。
// 验收讲解时可以把它理解为“文件子系统的总控接口”。
class FileSystem {
 public:
  static FileSystem &instance();

  // create/delete/mkdir/deldir 体现 UNIX-like 文件系统基本流程：
  // 先通过路径找到父目录 inode，再检查父目录 w/x 权限，最后操作目录项和 inode。
  bool createFile(const std::string &path, const std::string &initial_content = "");
  bool createDirectory(const std::string &path);
  bool deleteFile(const std::string &path);
  bool deleteDirectory(const std::string &path);
  // cd/dir/tree 是多级目录展示入口；目录 r/x 权限会影响列目录和路径穿越。
  bool changeDirectory(const std::string &path);
  void listDirectory();
  bool printTree(const std::string &path = "");

  // inodeForPath 是命令层进入 inode 世界的关键入口：
  // 用户输入的是路径字符串，文件系统内部真正操作的是 inode 编号。
  int inodeForPath(const std::string &path, int *entry_index = nullptr,
                   int *parent_inode = nullptr) const;
  bool readDirectory(int inode_id, int *length, int *files) const;
  bool changeToDirectory(const std::string &path);
  bool changeToParentDirectory();

  // open/close 只维护当前 Session 的打开文件表；真正读写发生在 read/write/append。
  int openFile(const std::string &path, const std::string &mode = "rw");
  bool closeFile(const std::string &path);
  bool appendFile(const std::string &path, const std::string &content);
  bool writeFile(const std::string &path, int position, const std::string &content);
  void readFile(const std::string &path);

  // rename/link/copy/move 都是目录项层面的高级操作，但语义不同：
  // link 共享 inode，copy 新建 inode，move 移动目录项，rename 改名或跨目录改名。
  bool rename(const std::string &source, const std::string &destination);
  bool link(const std::string &source, const std::string &destination);
  bool copy(const std::string &source, const std::string &destination_directory);
  bool move(const std::string &source, const std::string &destination_directory);
  // load 从宿主机普通文件读取字节，写入虚拟文件系统内部文件；
  // 导入后内容独立存在于 MyFileSystem 中，不再依赖宿主机源文件。
  bool load(const std::string &local_path, const std::string &destination);

  // 权限和状态展示命令。stat/df/tree 是验收展示 inode、索引块、空间回收的重点。
  bool chmod(const std::string &path, int mode);
  bool chgrp(const std::string &path, const std::string &group);
  bool stat(const std::string &path);
  void showDiskUsage();

  std::string currentDirectoryName() const;
  std::string currentPath() const;

 private:
  FileSystem() = default;

  // Session 首次建立后需要把当前目录初始化为 superBlock 中记录的根目录 inode。
  void initializeCurrentDirectory() const;
  // 目录权限 r/w/x 的含义不同于普通文件：r=列目录，w=增删目录项，x=路径穿越。
  bool requireDirectoryAccess(int inode_id, int access, bool report = true) const;
  // 递归删除前先做完整权限预检查，避免删到一半失败导致目录树半损坏。
  bool validateDirectoryTree(int inode_id) const;
  bool removeDirectoryContents(int inode_id);
};

#endif
