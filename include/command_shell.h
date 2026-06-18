#ifndef COMMAND_SHELL_H
#define COMMAND_SHELL_H

#include <string>

// 【模块定位】CommandShell 是命令解释层。
// 它只负责读取一行命令、解析参数、调用 FileSystem/UserManager/VolumeManager；
// 不直接操作 inode、目录项或数据块，体现命令层和文件系统内核层分离。
class CommandShell {
 public:
  void showHelp() const;
  void run();

 private:
  bool executeLine(const std::string &line);
  void showPrompt() const;
  static std::string trimLeft(std::string value);
  static bool parseNonNegative(const std::string &value, int *result);
};

#endif
