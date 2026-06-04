#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <sstream>
#include <string>
#include "command_shell.h"
#include "filesystem.h"
#include "fs_types.h"
#include "print.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"

namespace {

void printSeparator() {
  std::cout << "--------------------------------------------------------------------" << std::endl;
}

void printSuccess(const char *message) { std::cout << message << std::endl; }

}  // namespace

void CommandShell::showHelp() const {
  PRINT_FONT_YEL;
  std::cout << "--------------------------command list-----------------------------\n";
  std::cout << "---close file_name----------------关闭文件\n";
  std::cout << "---create file_name---------------建立文件\n";
  std::cout << "---deldir director_name-----------删除文件夹\n";
  std::cout << "---delfile file_name--------------删除文件\n";
  std::cout << "---delete file_name---------------删除文件\n";
  std::cout << "---unlink file_name---------------解除文件链接\n";
  std::cout << "---chmod mode file_name-----------修改文件权限\n";
  std::cout << "---chgrp group file_name----------修改文件所属组\n";
  std::cout << "---groupadd group_name------------新增用户组\n";
  std::cout << "---usermod user group-------------将用户加入组\n";
  std::cout << "---groups-------------------------显示用户组\n";
  std::cout << "---stat file_name-----------------显示文件inode信息\n";
  std::cout << "---df/free------------------------显示文件卷空间使用情况\n";
  std::cout << "---dir----------------------------显示当前目录中的目录和文件\n";
  std::cout << "---tree [dir_name]----------------递归显示目录树\n";
  std::cout << "---cd dir_name -------------------改变当前目录\n";
  std::cout << "---mkdir director_name------------建立目录\n";
  std::cout << "---open file_name [r|w|rw|a]------打开文件\n";
  std::cout << "---read file_name-----------------读文件\n";
  std::cout << "---rename old_name new_name-------重命名\n";
  std::cout << "---append file_name content-------追加文件\n";
  std::cout << "---write file_name pos content----写文件\n";
  std::cout << "---link src_file dst_file---------链接文件\n";
  std::cout << "---move src_file dst_dir----------移动文件\n";
  std::cout << "---copy name des_director_name----复制文件到目录\n";
  std::cout << "---useradd user_name passwd-------新增用户\n";
  std::cout << "---userdel user_name--------------删除用户\n";
  std::cout << "---passwd [user_name] passwd------修改用户密码\n";
  std::cout << "---login user_name----------------登录其他用户\n";
  std::cout << "---logout-------------------------退出系统\n";
  std::cout << "---users--------------------------显示所有用户\n";
  std::cout << "---clear--------------------------清空屏幕\n";
  std::cout << "---load src_file dst_file---------从本地文件系统导入文件\n";
  std::cout << "---format-------------------------格式化文件系统\n";
  std::cout << "---log----------------------------开关日志\n";
  std::cout << "---help---------------------------显示当前页面\n";
  PRINT_FONT_BLA;
}

void CommandShell::showPrompt() const {
  PRINT_FONT_RED;
  printf("%s", UserManager::instance().currentUser().user_name);
  PRINT_FONT_YEL;
  printf(":");
  PRINT_FONT_GRE;
  printf("%s", FileSystem::instance().currentPath().c_str());
  PRINT_FONT_BLA;
  printf(">");
}

std::string CommandShell::trimLeft(std::string value) {
  size_t first = value.find_first_not_of(" \t");
  return first == std::string::npos ? "" : value.substr(first);
}

bool CommandShell::parseNonNegative(const std::string &value, int *result) {
  if (value.empty() || result == nullptr) {
    return false;
  }

  char *end = nullptr;
  long parsed = strtol(value.c_str(), &end, 10);
  if (end == value.c_str() || *end != '\0' || parsed < 0 || parsed > MAX_FILE_SIZE) {
    return false;
  }

  *result = static_cast<int>(parsed);
  return true;
}

void CommandShell::run() {
  std::string line;
  while (true) {
    printSeparator();
    showPrompt();

    if (!std::getline(std::cin, line)) {
      return;
    }
    if (trimLeft(line).empty()) {
      continue;
    }

    if (!VirtualDisk::instance().lockCommand()) {
      return;
    }

    UserManager &users = UserManager::instance();
    bool keep_running = true;
    if (!users.exists(users.currentUser().user_name)) {
      fprintf(stderr, "当前用户不存在，请重新登录。\n");
      keep_running = false;
    } else if (FileSystem::instance().currentPath().empty()) {
      fprintf(stderr, "当前路径不存在，请重新登录。\n");
      keep_running = false;
    } else {
      keep_running = executeLine(line);
    }

    VirtualDisk::instance().unlockCommand();
    if (!keep_running) {
      return;
    }
  }
}

bool CommandShell::executeLine(const std::string &line) {
  FileSystem &fs = FileSystem::instance();
  UserManager &users = UserManager::instance();
  std::istringstream input(line);
  std::string command;
  input >> command;

  if (command == "help") {
    showHelp();
  } else if (command == "link") {
    std::string source, destination;
    input >> source >> destination;
    if (fs.link(source, destination)) {
      printSuccess("链接成功");
    }
  } else if (command == "mkdir") {
    std::string path;
    input >> path;
    if (fs.createDirectory(path)) {
      printSuccess("目录创建成功");
    }
  } else if (command == "dir") {
    fs.listDirectory();
  } else if (command == "tree") {
    std::string path;
    input >> path;
    if (fs.printTree(path)) {
      printSuccess("文件树显示完成");
    }
  } else if (command == "cd") {
    std::string path;
    input >> path;
    if (fs.changeDirectory(path)) {
      printSuccess("目录切换成功");
    }
  } else if (command == "create") {
    std::string path, content;
    input >> path;
    std::getline(input, content);
    if (fs.createFile(path, trimLeft(content))) {
      printSuccess("文件创建成功");
    }
  } else if (command == "delfile" || command == "delete" || command == "unlink") {
    std::string path;
    input >> path;
    fs.deleteFile(path);
  } else if (command == "chmod") {
    std::string mode, path;
    input >> mode >> path;
    char *end = nullptr;
    long parsed = strtol(mode.c_str(), &end, 8);
    if (end == mode.c_str() || *end != '\0' || parsed < 0 || parsed > 0777) {
      fprintf(stderr, "权限模式错误\n");
    } else {
      if (fs.chmod(path, static_cast<int>(parsed))) {
        printSuccess("权限修改成功");
      }
    }
  } else if (command == "chgrp") {
    std::string group, path;
    input >> group >> path;
    if (fs.chgrp(path, group)) {
      printSuccess("所属组修改成功");
    }
  } else if (command == "deldir") {
    std::string path;
    input >> path;
    fs.deleteDirectory(path);
  } else if (command == "append") {
    std::string path, content;
    input >> path;
    std::getline(input, content);
    if (fs.appendFile(path, trimLeft(content))) {
      printSuccess("追加成功");
    }
  } else if (command == "write") {
    std::string path, position_text, content;
    input >> path >> position_text;
    std::getline(input, content);
    int position = 0;
    if (!parseNonNegative(position_text, &position)) {
      fprintf(stderr, "错误：Position must be non-negative.\n");
    } else {
      if (fs.writeFile(path, position, trimLeft(content))) {
        printSuccess("写入成功");
      }
    }
  } else if (command == "open") {
    std::string path, mode = "rw";
    input >> path;
    input >> mode;
    if (fs.openFile(path, mode) > 0) {
      printSuccess("打开成功");
    }
  } else if (command == "read") {
    std::string path;
    input >> path;
    fs.readFile(path);
  } else if (command == "close") {
    std::string path;
    input >> path;
    fs.closeFile(path);
  } else if (command == "logout") {
    return false;
  } else if (command == "rename") {
    std::string source, destination;
    input >> source >> destination;
    if (fs.rename(source, destination)) {
      printSuccess("重命名成功");
    }
  } else if (command == "copy") {
    std::string source, destination;
    input >> source >> destination;
    if (fs.copy(source, destination)) {
      printSuccess("复制成功");
    }
  } else if (command == "useradd") {
    std::string name, password;
    input >> name >> password;
    if (users.addUser(name, password, users.currentUser().user_name)) {
      printSuccess("用户创建成功");
    }
  } else if (command == "userdel") {
    std::string name;
    input >> name;
    if (users.deleteUser(name)) {
      printSuccess("用户删除成功");
    }
  } else if (command == "passwd") {
    std::string first, second;
    input >> first >> second;
    if (first.empty()) {
      fprintf(stderr, "参数不足\n");
    } else if (second.empty()) {
      if (users.changePassword(users.currentUser().user_name, first)) {
        printSuccess("密码修改成功");
      }
    } else {
      if (users.changePassword(first, second)) {
        printSuccess("密码修改成功");
      }
    }
  } else if (command == "users") {
    users.showUsers();
  } else if (command == "groupadd") {
    std::string group;
    input >> group;
    if (users.addGroup(group)) {
      printSuccess("用户组创建成功");
    }
  } else if (command == "usermod") {
    std::string user, group;
    input >> user >> group;
    if (users.addUserToGroup(user, group)) {
      printSuccess("用户加入组成功");
    }
  } else if (command == "groups") {
    users.showGroups();
  } else if (command == "stat") {
    std::string path;
    input >> path;
    fs.stat(path);
  } else if (command == "df" || command == "free") {
    fs.showDiskUsage();
  } else if (command == "login") {
    std::string name;
    input >> name;
    if (users.login(name.c_str())) {
      printSuccess("登录成功");
    }
  } else if (command == "move") {
    std::string source, destination;
    input >> source >> destination;
    if (fs.move(source, destination)) {
      printSuccess("移动成功");
    }
  } else if (command == "load") {
    std::string source, destination;
    input >> source >> destination;
    if (fs.load(source, destination)) {
      printSuccess("导入成功");
    }
  } else if (command == "format") {
    if (users.currentUser().user_name != std::string("root")) {
      fprintf(stderr, "无权限\n");
      return true;
    }
    VolumeManager::instance().format(root_path);
    users.login("root", "root");
    std::cout << "文件系统已格式化，当前用户已切换为root。" << std::endl;
  } else if (command == "clear") {
    system("clear");
  } else if (command == "log") {
    std::cout << (VirtualDisk::instance().toggleLog() ? "日志已开启" : "日志已关闭") << std::endl;
  } else {
    std::cout << "错误指令，请重新输入" << std::endl;
  }

  return true;
}
