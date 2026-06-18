#ifndef VOLUME_MANAGER_H
#define VOLUME_MANAGER_H

// 【模块定位】VolumeManager 管理文件卷生命周期。
// format 负责建立一个全新的 MyFileSystem；open 负责挂载已有文件卷；
// showUsage 对应 df/free，用于展示空闲块和 inode 使用情况。
class VolumeManager {
 public:
  static VolumeManager &instance();

  bool format(const char *file_name);
  bool open(const char *file_name);
  bool close();
  void showUsage() const;

 private:
  VolumeManager() = default;

  // 通过 magic/version/块大小/inode 大小判断已有卷是否符合当前结构。
  bool isCompatible() const;
  // 初始化顺序对应课程设计概念：超级块 -> inode 位图 -> 空闲块栈 -> 系统文件 -> 默认用户。
  void initializeSuperBlock();
  void initializeSystemFiles();
  void initializeDefaultUsers();
};

#endif
