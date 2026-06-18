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

void printSuccess(const char *message) {
  PRINT_FONT_GRE;
  std::cout << "[OK] " << message << std::endl;
  PRINT_FONT_BLA;
}

}  // namespace


//命令解释层。
//用户输入 format、login、mkdir、create、open、read、write、delete 等命令后，都会先进入 CommandShell。
//CommandShell 主要做三件事：
//第一，读取用户输入；
//第二，解析命令和参数；
//第三，把命令转发给 FileSystem、FileService 或 UserManager 等业务模块。

void CommandShell::showHelp() const {
  PRINT_FONT_YEL;
  std::cout << "+-------------------------- command list ---------------------------+\n";
  std::cout << "  ---close file_name----------------关闭文件\n";
  std::cout << "  ---create file_name---------------建立文件\n";
  std::cout << "  ---deldir director_name-----------删除文件夹\n";
  std::cout << "  ---delfile file_name--------------删除文件\n";
  std::cout << "  ---delete file_name---------------删除文件\n";
  std::cout << "  ---unlink file_name---------------解除文件链接\n";
  std::cout << "  ---chmod mode file_name-----------修改文件权限\n";
  std::cout << "  ---chgrp group file_name----------修改文件所属组\n";
  std::cout << "  ---groupadd group_name------------新增用户组\n";
  std::cout << "  ---usermod user group-------------将用户加入组\n";
  std::cout << "  ---groups-------------------------显示用户组\n";
  std::cout << "  ---stat file_name-----------------显示文件inode信息\n";
  std::cout << "  ---df/free------------------------显示文件卷空间使用情况\n";
  std::cout << "  ---dir----------------------------显示当前目录中的目录和文件\n";
  std::cout << "  ---tree [dir_name]----------------递归显示目录树\n";
  std::cout << "  ---cd dir_name -------------------改变当前目录\n";
  std::cout << "  ---mkdir director_name------------建立目录\n";
  std::cout << "  ---open file_name [r|w|rw|a]------打开文件\n";
  std::cout << "  ---read file_name-----------------读文件\n";
  std::cout << "  ---rename old_name new_name-------重命名\n";
  std::cout << "  ---append file_name content-------追加文件\n";
  std::cout << "  ---write file_name pos content----写文件\n";
  std::cout << "  ---link src_file dst_file---------链接文件\n";
  std::cout << "  ---move src_file dst_dir----------移动文件\n";
  std::cout << "  ---copy name des_director_name----复制文件到目录\n";
  std::cout << "  ---useradd user_name passwd-------新增用户\n";
  std::cout << "  ---userdel user_name--------------删除用户\n";
  std::cout << "  ---passwd [user_name] passwd------修改用户密码\n";
  std::cout << "  ---login user_name----------------登录其他用户\n";
  std::cout << "  ---logout-------------------------退出系统\n";
  std::cout << "  ---users--------------------------显示所有用户\n";
  std::cout << "  ---clear--------------------------清空屏幕\n";
  std::cout << "  ---load src_file dst_file---------从本地文件系统导入文件\n";
  std::cout << "  ---format-------------------------格式化文件系统\n";
  std::cout << "  ---log----------------------------开关日志\n";
  std::cout << "  ---help---------------------------显示当前页面\n";
  std::cout << "+-------------------------------------------------------------------+\n";
  PRINT_FONT_BLA;
}

void CommandShell::showPrompt() const {
  // 提示符由当前用户和当前路径组成，例如 root:/proj/src>。
  // currentPath() 会实时从 inode.parent_inode 反推，因此能发现当前目录被删等异常。
  PRINT_FONT_RED;
  printf("%s", UserManager::instance().currentUser().user_name);
  PRINT_FONT_YEL;
  printf(":");
  PRINT_FONT_GRE;
  printf("%s", FileSystem::instance().currentPath().c_str());
  PRINT_FONT_BLA;
  printf("> ");
}

std::string CommandShell::trimLeft(std::string value) {
  size_t first = value.find_first_not_of(" \t");
  return first == std::string::npos ? "" : value.substr(first);
}

bool CommandShell::parseNonNegative(const std::string &value, int *result) {
  // write 的偏移必须是非负十进制整数；这里集中做输入校验，
  // 防止 strtol 的部分解析导致 "12abc" 被误接受。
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

    // 每条命令都以“加锁 -> 刷新磁盘映像 -> 执行 -> 刷盘解锁”的方式运行。
    // 这是 v3 简单多终端交互的核心：基于 flock 做命令级串行协同，
    // 不是完整的并行文件系统；它的目标是避免多个终端同时修改超级块、位图和目录项。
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
  // CommandShell 只负责把一行文本拆成命令和参数，再转给 FileSystem/UserManager。
  // 这样命令解析、文件系统业务和底层块管理保持分层，验收讲代码时也更清楚。
  FileSystem &fs = FileSystem::instance();
  UserManager &users = UserManager::instance();
  std::istringstream input(line);
  std::string command;
  input >> command;

  if (command == "help") {
    // help 只展示命令菜单，不触碰文件系统结构。
    showHelp();
  } else if (command == "link") {
    // link 创建硬链接：新增目录项，指向源文件同一个 inode。
    std::string source, destination;
    input >> source >> destination;
    if (fs.link(source, destination)) {
      printSuccess("链接成功");
    }
  } else if (command == "mkdir") {
    // mkdir 最终会分配目录 inode，并在父目录中插入目录项。
    std::string path;
    input >> path;
    if (fs.createDirectory(path)) {
      printSuccess("目录创建成功");
    }
  } else if (command == "dir") {
    // dir 列出当前目录的目录项，需要目录 r 权限。
    fs.listDirectory();
  } else if (command == "tree") {
    // tree 递归展示目录项层级，是验收多级目录结构的直观命令。
    std::string path;
    input >> path;
    if (fs.printTree(path)) {
      printSuccess("文件树显示完成");
    }
  } else if (command == "cd") {
    // cd/chdir 只改变当前 Session 的 current_directory，不修改磁盘目录内容。
    std::string path;
    input >> path;
    if (fs.changeDirectory(path)) {
      printSuccess("目录切换成功");
    }
  } else if (command == "create") {
    // create 分配文件 inode，插入目录项；可选初始内容会立即写入数据块。
    std::string path, content;
    input >> path;
    std::getline(input, content);
    if (fs.createFile(path, trimLeft(content))) {
      printSuccess("文件创建成功");
    }
  } else if (command == "delfile" || command == "delete" || command == "unlink") {
    // 三个命令都删除一个目录项；如果 link_count 归零，再释放 inode 和数据块。
    std::string path;
    input >> path;
    fs.deleteFile(path);
  } else if (command == "chmod") {
    // chmod 修改 inode.mode，影响 owner/group/other 权限位；不是递归 chmod。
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
    // chgrp 修改 inode 所属组，配合 group 权限位实现组访问控制。
    std::string group, path;
    input >> group >> path;
    if (fs.chgrp(path, group)) {
      printSuccess("所属组修改成功");
    }
  } else if (command == "deldir") {
    // deldir 递归删除目录树，删除前会先检查整棵树权限。
    std::string path;
    input >> path;
    fs.deleteDirectory(path);
  } else if (command == "append") {
    // append 写入到文件末尾，仍需要文件已 open 且具备写模式和写权限。
    std::string path, content;
    input >> path;
    std::getline(input, content);
    if (fs.appendFile(path, trimLeft(content))) {
      printSuccess("追加成功");
    }
  } else if (command == "write") {
    // write 指定字节偏移写入，底层会经 BlockMapper 映射到直接/间接数据块。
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
    // open 建立当前 Session 的打开文件表项，不立即读写文件内容。
    std::string path, mode = "rw";
    input >> path;
    input >> mode;
    if (fs.openFile(path, mode) > 0) {
      printSuccess("打开成功");
    }
  } else if (command == "read") {
    // read 从已打开文件读取内容，FileService 会再次检查读权限和打开模式。
    std::string path;
    input >> path;
    fs.readFile(path);
  } else if (command == "close") {
    // close 释放当前 Session 的打开文件表项，不删除文件。
    std::string path;
    input >> path;
    fs.closeFile(path);
  } else if (command == "logout") {
    // logout 退出命令循环，main 随后关闭文件卷。
    return false;
  } else if (command == "rename") {
    // rename 修改目录项名字；跨目录时还要更新目录 parent_inode 并防止目录环。
    std::string source, destination;
    input >> source >> destination;
    if (fs.rename(source, destination)) {
      printSuccess("重命名成功");
    }
  } else if (command == "copy") {
    // copy 分配新 inode 和新数据块，与硬链接共享 inode 的语义不同。
    std::string source, destination;
    input >> source >> destination;
    if (fs.copy(source, destination)) {
      printSuccess("复制成功");
    }
  } else if (command == "useradd") {
    // 用户命令操作的是虚拟文件系统内部 user_info 文件，不调用宿主机用户系统。
    std::string name, password;
    input >> name >> password;
    if (users.addUser(name, password, users.currentUser().user_name)) {
      printSuccess("用户创建成功");
    }
  } else if (command == "userdel") {
    // userdel 清空 user_info 中的用户记录，并处理用户树父子关系。
    std::string name;
    input >> name;
    if (users.deleteUser(name)) {
      printSuccess("用户删除成功");
    }
  } else if (command == "passwd") {
    // passwd 修改虚拟磁盘中的用户表记录；root 可改任意用户，普通用户只能改自己。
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
    // users 展示 user_info 文件中的有效用户记录。
    users.showUsers();
  } else if (command == "groupadd") {
    // groupadd 在 group_info 中增加一个“组本身”记录。
    std::string group;
    input >> group;
    if (users.addGroup(group)) {
      printSuccess("用户组创建成功");
    }
  } else if (command == "usermod") {
    // usermod user group 在 group_info 中增加“用户属于组”的成员记录。
    std::string user, group;
    input >> user >> group;
    if (users.addUserToGroup(user, group)) {
      printSuccess("用户加入组成功");
    }
  } else if (command == "groups") {
    // groups 展示组和组成员，验证用户组权限时常用。
    users.showGroups();
  } else if (command == "stat") {
    // stat 展示 inode 元数据、链接数和混合索引块编号，是验收重点。
    std::string path;
    input >> path;
    fs.stat(path);
  } else if (command == "df" || command == "free") {
    // df/free 从 inode 位图和空闲块栈统计空间使用情况。
    fs.showDiskUsage();
  } else if (command == "login") {
    // login 只切换当前 Session 的 currentUser，多终端之间互不影响。
    std::string name;
    input >> name;
    if (users.login(name.c_str())) {
      printSuccess("登录成功");
    }
  } else if (command == "move") {
    // move 移动普通文件目录项，不复制文件数据。
    std::string source, destination;
    input >> source >> destination;
    if (fs.move(source, destination)) {
      printSuccess("移动成功");
    }
  } else if (command == "load") {
    // load 把宿主机普通文件内容导入虚拟文件系统文件。
    std::string source, destination;
    input >> source >> destination;
    if (fs.load(source, destination)) {
      printSuccess("导入成功");
    }
  } else if (command == "format") {
    // format 是全卷重建，会清空 MyFileSystem；只允许 root 执行。
    if (users.currentUser().user_name != std::string("root")) {
      fprintf(stderr, "无权限\n");
      return true;
    }
    VolumeManager::instance().format(root_path);
    users.login("root", "root");
    std::cout << "文件系统已格式化，当前用户已切换为root。" << std::endl;
  } else if (command == "clear") {
    // clear 只清屏，不影响文件系统状态。
    system("clear");
  } else if (command == "log") {
    // log 开关底层块读写日志，便于验收时观察分配/刷新过程。
    std::cout << (VirtualDisk::instance().toggleLog() ? "日志已开启" : "日志已关闭") << std::endl;
  } else {
    std::cout << "错误指令，请重新输入" << std::endl;
  }

  return true;
}
