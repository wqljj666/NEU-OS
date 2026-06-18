#include <cstdlib>
#include <iostream>
#include <limits>
#include "command_shell.h"
#include "fs_types.h"
#include "user_manager.h"
#include "volume_manager.h"

namespace {

void printSeparator() {
  std::cout << "--------------------------------------------------------------------" << std::endl;
}

bool initializeFileSystem() {
  char choice = '\0';
  while (true) {
    std::cout << "是否初始化文件系统，若初始化，则之前的信息将消失!  Y/N" << std::endl;
    if (!(std::cin >> choice)) {
      return false;
    }

    if (choice == 'Y' || choice == 'y') {
      return VolumeManager::instance().format(root_path);
    }
    if (choice == 'N' || choice == 'n') {
      return VolumeManager::instance().open(root_path);
    }

    std::cout << "输入有误，请处输入Y/N" << std::endl;
    printSeparator();
  }

}

}  // namespace

int main() {
  if (!initializeFileSystem()) {
    return 1;
  }

  UserManager &users = UserManager::instance();
  while (!users.login()) {
  }

  std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
  system("clear");
  std::cout << "登陆成功！欢迎您，" << users.currentUser().user_name << std::endl;


  
  // 真正复杂的命令解析并不写在 main 里，而是交给 CommandShell。
  CommandShell shell;
  shell.showHelp();
  shell.run();

  VolumeManager::instance().close();
  return 0;
}
