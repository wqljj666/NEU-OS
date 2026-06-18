#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <algorithm>
#include <string>
#include <vector>
#include "access_control.h"
#include "directory_store.h"
#include "file_service.h"
#include "filesystem.h"
#include "path_resolver.h"
#include "print.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"

//FileSystem 是文件子系统的业务外观层。
//命令层不直接操作 inode、目录项和数据块，而是调用 FileSystem。
//FileSystem 再协调路径解析、权限检查、目录项维护、inode 和数据块读写等模块，把一个用户命令转化成完整的文件系统操作流程。


// 【模块定位】本文件实现 FileSystem 中“命令直接调用”的公共能力：
// cd/dir/tree/open/read/write/load/chmod/chgrp/stat/df 等。
// 它是项目总体业务层的入口：负责把用户命令连接到路径解析、目录项读取、
// Session 打开表、权限判断、FileService 读写服务和 VolumeManager 空间统计。
// 它不直接关心虚拟磁盘 fd、mmap 字节布局，也不直接维护 inode 位图或空闲块栈。

namespace {

const char *fileTypeName(file_type type) {
  static const char *names[] = {"FILE", "DIRE", "USER"};
  return names[type];
}

void printBlockList(const char *label, const std::vector<int> &blocks) {
  fprintf(stdout, "[%s]", label);
  if (blocks.empty()) {
    fprintf(stdout, "0\n");
    return;
  }

  for (size_t i = 0; i < blocks.size(); ++i) {
    fprintf(stdout, "%s%d", i == 0 ? "" : ",", blocks[i]);
  }
  fprintf(stdout, "\n");
}

void collectIndirectBlocks(int root_block, int level, std::vector<int> *index_blocks,
                           std::vector<int> *data_blocks) {
  if (root_block <= 0 || level <= 0 || index_blocks == nullptr || data_blocks == nullptr) {
    return;
  }

  // stat 用于验收展示索引结构：这里递归收集索引块和最终数据块编号。
  // 【答辩可讲】这里不是 FAT 链式分配；文件内容位置由 inode.address[] 和索引块确定。
  index_blocks->push_back(root_block);
  indexBlock *block = VirtualDisk::instance().indexBlockAt(root_block);
  for (int child : block->data_block) {
    if (child <= 0) {
      continue;
    }
    if (level == 1) {
      data_blocks->push_back(child);
    } else {
      collectIndirectBlocks(child, level - 1, index_blocks, data_blocks);
    }
  }
}

std::string treeNodeName(const std::string &name, const inode *node) {
  if (node == nullptr) {
    return name;
  }
  return node->type == DIR_TYPE && name != "/" ? name + "/" : name;
}

std::vector<dirEntry> visibleEntries(int directory_inode) {
  // tree/dir 展示的是用户视图，而不是所有磁盘内部文件。
  // 因此这里会过滤 USER_TYPE 的 user_info/group_info 元数据文件。
  std::vector<dirEntry> entries;
  int count = DirectoryStore::instance().entryCount(directory_inode);
  for (int i = 0; i < count; ++i) {
    dirEntry entry;
    if (!DirectoryStore::instance().read(directory_inode, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == USER_TYPE) {
      // 用户表/组表是真实文件，但不属于用户目录视图，dir/tree 中隐藏。
      continue;
    }
    entries.push_back(entry);
  }
  return entries;
}

void printTreeNode(int inode_id, const std::string &name, const std::string &prefix, bool is_last,
                   bool is_root, int depth) {
  if (inode_id <= 0 || depth > MAX_INODE_NUMBER) {
    return;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (!is_root) {
    fprintf(stdout, "%s%s%s\n", prefix.c_str(), is_last ? "`-- " : "|-- ",
            treeNodeName(name, node).c_str());
  } else {
    fprintf(stdout, "%s\n", treeNodeName(name, node).c_str());
  }

  if (node->type != DIR_TYPE) {
    // 普通文件是叶子节点，不再继续读取目录项。
    return;
  }

  std::string child_prefix = is_root ? "" : prefix + (is_last ? "    " : "|   ");
  // tree 需要同时具备目录读权限和执行/穿越权限；否则只能提示权限不足。
  if (!AccessControl::instance().canAccessDirectory(inode_id, 04) ||
      !AccessControl::instance().canAccessDirectory(inode_id, 01)) {
    fprintf(stdout, "%s`-- [permission denied]\n", child_prefix.c_str());
    return;
  }

  std::vector<dirEntry> entries = visibleEntries(inode_id);
  // tree 的递归本质是：读取当前目录文件中的 dirEntry，再根据每个 file_id 找下一层 inode。
  // 多级目录不是额外的树结构，而是目录文件一层层组织出来的。
  for (size_t i = 0; i < entries.size(); ++i) {
    bool child_is_last = i + 1 == entries.size();
    printTreeNode(entries[i].file_id, entries[i].file_name, child_prefix, child_is_last, false,
                  depth + 1);
  }
}

}  // namespace

FileSystem &FileSystem::instance() {
  // 【验收讲解】FileSystem 使用单例，是为了在一个进程内统一协调各个子模块。
  // CommandShell、兼容 API 和测试代码拿到的是同一个业务总控对象，
  // 从而共享同一套 Session、PathResolver、DirectoryStore、FileService 调用链。
  // 多终端时每个进程有自己的单例和 Session，但通过同一个 MyFileSystem 文件协同。
  static FileSystem file_system;
  return file_system;
}

void FileSystem::initializeCurrentDirectory() const {
  Session &session = Session::instance();
  if (session.currentDirectory() < 0) {
    // 刚 format/open 后，Session 可能还没有当前目录；此时以 superBlock 记录的根目录为准。
    session.setCurrentDirectory(VirtualDisk::instance().superBlockAt()->root_dir_id);
  }
}

bool FileSystem::requireDirectoryAccess(int inode_id, int access, bool report) const {
  initializeCurrentDirectory();
  // 目录权限和普通文件权限语义不同：r 表示列目录，w 表示增删改目录项，
  // x 表示路径穿越。调用方用 04/02/01 组合声明需要的目录能力。
  // 【答辩可讲】create/delete 需要父目录 w+x，cd 主要需要目标目录 x，dir 主要需要当前目录 r。
  if (!AccessControl::instance().canAccessDirectory(inode_id, access)) {
    if (report) {
      fprintf(stderr, "无权限\n");
    }
    return false;
  }
  return true;
}

int FileSystem::inodeForPath(const std::string &path, int *entry_index, int *parent_inode) const {
  // 用户命令操作的是路径字符串，但 inode 文件系统内部真正识别的是 inode 号。
  // entry_index/parent_inode 供 delete/rename 等需要修改父目录项的命令使用。
  // 【答辩可讲】这是命令层进入 inode 世界的关键入口：read/write/delete/stat 都要先经过它。
  int inode_id = PathResolver::instance().resolve(path.c_str(), entry_index, parent_inode);
  if (inode_id < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
  }
  return inode_id;
}

bool FileSystem::readDirectory(int inode_id, int *length, int *files) const {
  // 兼容旧接口的目录读取：把目录文件中的每个 dirEntry 转成 inode 号数组。
  // 新代码更常用 DirectoryStore，但保留这个入口方便原测试和旧 API。
  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (node->type != DIR_TYPE || !requireDirectoryAccess(inode_id, 04)) {
    *length = 0;
    return false;
  }

  *length = DirectoryStore::instance().entryCount(inode_id);
  for (int i = 0; i < *length; ++i) {
    dirEntry entry;
    files[i] = DirectoryStore::instance().read(inode_id, i, &entry) ? entry.file_id : -1;
  }
  return true;
}

bool FileSystem::changeToDirectory(const std::string &path) {
  // cd 不是修改目录文件内容，而是修改当前 Session 的 current_directory_。
  // 因为进入目录属于路径穿越，所以需要目录 x 权限。
  int inode_id = PathResolver::instance().resolve(path.c_str());
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type != DIR_TYPE) {
    fprintf(stderr, "无此目录\n");
    return false;
  }
  if (!requireDirectoryAccess(inode_id, 01)) {
    return false;
  }

  // 当前目录保存在 Session 中；一个终端 cd 不会改变另一个终端的当前目录。
  Session::instance().setCurrentDirectory(inode_id);
  return true;
}

bool FileSystem::changeToParentDirectory() {
  // ".." 没有作为真实目录项写入目录文件，而是通过当前目录 inode.parent_inode 计算。
  inode *node = VirtualDisk::instance().inodeAt(Session::instance().currentDirectory());
  if (node->parent_inode <= 0) {
    fprintf(stderr, "已到根目录\n");
    return false;
  }
  if (!requireDirectoryAccess(Session::instance().currentDirectory(), 01)) {
    return false;
  }

  Session::instance().setCurrentDirectory(node->parent_inode);
  return true;
}

bool FileSystem::changeDirectory(const std::string &path) {
  if (path == ".") {
    return true;
  }
  if (path == "..") {
    return changeToParentDirectory();
  }
  return changeToDirectory(path);
}

void FileSystem::listDirectory() {
  // dir 读取当前目录文件中的 dirEntry 数组。目录 r 权限代表“能列出目录项”。
  int current = Session::instance().currentDirectory();
  if (!requireDirectoryAccess(current, 04)) {
    return;
  }

  int entries = DirectoryStore::instance().entryCount(current);
  // 每个有效目录项只提供名字和 inode 号；展示 owner/size/link 等信息时，
  // 还要再根据 file_id 读取对应 inode。
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (!DirectoryStore::instance().read(current, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == USER_TYPE) {
      continue;
    }

    PRINT_FONT_YEL;
    fprintf(stdout, "[type]%s ", fileTypeName(node->type));
    PRINT_FONT_GRE;
    fprintf(stdout, "[name]%s ", entry.file_name);
    PRINT_FONT_RED;
    fprintf(stdout, "[owner]%s [group]%s [size]%d [inode]%d [link]%d\n",
            node->owner_name, node->group_name, node->length, node->id, node->link_count);
    PRINT_FONT_BLA;
  }
  fprintf(stdout, "\n");
}

bool FileSystem::printTree(const std::string &path) {
  // tree 递归展示目录结构，适合验收说明“多级目录 = 目录项递归引用 inode”。
  // 它不维护额外树结构，而是从指定 inode 开始不断读取目录文件中的 dirEntry。
  initializeCurrentDirectory();
  std::string target = path.empty() ? "." : path;
  int inode_id = PathResolver::instance().resolve(target.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (node->type != DIR_TYPE) {
    printTreeNode(inode_id, target, "", true, true, 0);
    return true;
  }

  std::string name;
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  if (inode_id == root) {
    name = "/";
  } else if (target == "." || target.empty()) {
    name = PathResolver::instance().currentDirectoryName();
  } else {
    int entry_index = -1;
    int parent = -1;
    if (PathResolver::instance().resolve(target.c_str(), &entry_index, &parent) > 0 &&
        entry_index >= 0) {
      dirEntry entry;
      if (DirectoryStore::instance().read(parent, entry_index, &entry)) {
        name = entry.file_name;
      }
    }
  }
  if (name.empty()) {
    name = target;
  }

  printTreeNode(inode_id, name, "", true, true, 0);
  return true;
}

int FileSystem::openFile(const std::string &path, const std::string &mode) {
  // 【验收讲解】open 的作用不是读取文件内容，而是在当前 Session 中登记打开表项。
  // 本项目用 inode 号作为打开表 key，并记录 r/w/rw/a 转换后的 OPEN_READ/OPEN_WRITE 位。
  // 后续 read/write/append 会依据这个打开模式继续检查，模拟“先 open 后读写”的流程。
  int inode_id = inodeForPath(path);
  if (inode_id < 0) {
    return 0;
  }

  int open_mode = 0;
  // 命令行中的 r/w/rw/a 最终转换为 Session 打开表中的位标记。
  // a 在这里记录为可写；真正“写到末尾”的语义由 append 命令设置偏移实现。
  if (mode.empty() || mode == "rw") {
    open_mode = OPEN_READ | OPEN_WRITE;
  } else if (mode == "r") {
    open_mode = OPEN_READ;
  } else if (mode == "w" || mode == "a") {
    open_mode = OPEN_WRITE;
  } else {
    fprintf(stderr, "打开模式错误，支持 r/w/rw/a\n");
    return 0;
  }

  // open 阶段即检查文件权限，避免“打开成功但 read/write 才失败”的交互误导。
  // 这里检查的是 inode.mode 所代表的用户权限；稍后 read/write 还会检查 Session 打开模式。
  if ((open_mode & OPEN_READ) && !AccessControl::instance().canRead(inode_id)) {
    fprintf(stderr, "无权限\n");
    return 0;
  }
  if ((open_mode & OPEN_WRITE) && !AccessControl::instance().canWrite(inode_id)) {
    fprintf(stderr, "无权限\n");
    return 0;
  }

  if (Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "文件已打开。\n");
    return inode_id;
  }
  // 【答辩可讲】open 只是建立当前 Session 的打开文件状态，不等于真正读取文件内容。
  Session::instance().openFile(inode_id, open_mode);
  return inode_id;
}

bool FileSystem::closeFile(const std::string &path) {
  // close 只从当前 Session 打开文件表移除 inode，不释放 inode 或数据块。
  // 因此 close 后文件仍存在；它只是结束当前终端对这个 inode 的打开状态。
  int inode_id = inodeForPath(path);
  if (inode_id < 0) {
    fprintf(stderr, "不存在的文件。\n");
    return true;
  }
  if (!Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "未打开的文件。\n");
    return true;
  }

  Session::instance().closeFile(inode_id);
  return true;
}

bool FileSystem::appendFile(const std::string &path, const std::string &content) {
  // append 是用户命令入口，真正的“从文件末尾写入”由 FileService::append 完成。
  // 讲解时可以强调：append 不单独实现一套块分配逻辑，而是把写入位置设为 inode.length，
  // 再复用 write -> FileStore::rawWrite -> BlockMapper 的完整路径。
  int inode_id = inodeForPath(path);
  if (inode_id <= 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "文件不是文件类型。\n");
    return false;
  }
  return FileService::instance().append(inode_id, static_cast<int>(content.size()), content.c_str()) ==
         static_cast<int>(content.size());
}

bool FileSystem::writeFile(const std::string &path, int position, const std::string &content) {
  // write 支持指定偏移写入；偏移换算成逻辑块后由 FileStore/BlockMapper 完成块映射。
  // 这里是命令层进入文件数据写入生命周期的入口：
  // 路径 -> inode -> FileService 权限/打开模式检查 -> FileStore 字节流写入 -> BlockMapper 分配块。
  int inode_id = inodeForPath(path);
  if (inode_id <= 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "文件未打开或不是文件类型。\n");
    return false;
  }
  return FileService::instance().write(inode_id, position, static_cast<int>(content.size()),
                                       content.c_str()) ==
         static_cast<int>(content.size());
}

void FileSystem::readFile(const std::string &path) {
  // read 从当前文件 inode.length 范围内顺序读出内容；具体权限和打开模式由 FileService 检查。
  // read 命令没有维护 POSIX fd 游标，而是按块循环读取整个文件，便于课堂展示文件内容。
  // 每次循环读取一个 BLOCK_SIZE 大小的片段，底层会继续走逻辑块到物理块的映射。
  int inode_id = inodeForPath(path);
  if (inode_id < 0) {
    fprintf(stderr, "读取出错\n");
    return;
  }
  if (!Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "未打开\n");
    return;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  std::vector<char> buffer(BLOCK_SIZE);
  int total = 0;
  PRINT_FONT_GRE
  while (total < node->length) {
    // read 命令按块循环输出。total 是本次命令内部的读取位置，
    // 不是保存在 Session 中的 POSIX fd 游标。
    int chunk = std::min(BLOCK_SIZE, node->length - total);
    int length = FileService::instance().read(inode_id, total, chunk, buffer.data());
    if (length <= 0) {
      break;
    }
    for (int i = 0; i < length; ++i) {
      putc(buffer[i], stdout);
    }
    total += length;
  }
  PRINT_FONT_RED
  fprintf(stdout, "\n共读取%d字节\n", total);
  PRINT_FONT_BLA;
}

//【】本地文件导入
//跨越了两个系统
bool FileSystem::load(const std::string &local_path, const std::string &destination) {
  // load 是“宿主机文件 -> 虚拟文件系统文件”的导入过程。
  // 导入后字节写入 MyFileSystem 的数据块，不再引用宿主机源文件。
  // 这是验收中展示“大文件、多级索引、df 空间变化”的常用入口：
  // 按 BLOCK_SIZE 流式读取本地文件，再不断 append 到目标 inode。
  
  //1 打开宿主机本地文件
  int file_descriptor = ::open(local_path.c_str(), O_RDONLY);
  if (file_descriptor < 0) {
    fprintf(stderr, "不存在文件%s\n", local_path.c_str());
    return false;
  }

  //2 找到虚拟文件系统目标文件
  int inode_id = inodeForPath(destination);
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type != FILE_TYPE) {
    fprintf(stderr, "不存在文件%s\n", destination.c_str());
    close(file_descriptor);
    return false;
  }

  //3 权限和打开状态检查
  if (!AccessControl::instance().canManage(inode_id)) {
    // load 会覆盖/扩展虚拟文件系统内部文件内容，因此需要当前用户能管理目标 inode。
    fprintf(stderr, "无权限\n");
    close(file_descriptor);
    return false;
  }
  if (!Session::instance().isOpen(inode_id)) {
    // load 最终调用 append 写目标文件，所以要求目标文件已在当前 Session 中打开。
    fprintf(stderr, "未打开\n");
    close(file_descriptor);
    return false;
  }

  //4 分块导入

  // 从宿主机文件读一块
  //   ↓
  // append 到虚拟文件系统目标文件末尾
  //   ↓
  // 继续读下一块
  //
  //使用 BLOCK_SIZE 缓冲区，避免一次性把大文件全读入内存。
  std::vector<char> buffer(BLOCK_SIZE);
  while (true) {
    ssize_t length = read(file_descriptor, buffer.data(), buffer.size());
    if (length == 0) {
      break;
    }
    if (length < 0) {
      if (errno == EINTR) {
        continue;
      }//EINTR表示系统调用被信号中断，就重试。
      fprintf(stderr, "读取本地文件失败\n");
      close(file_descriptor);
      return false;
    }
    if (FileService::instance().append(inode_id, static_cast<int>(length), buffer.data()) != length) {
      // append 会继续检查打开模式和写权限，并通过 FileStore/BlockMapper 分配数据块。
      fprintf(stderr, "导入文件失败\n");
      close(file_descriptor);
      return false;
    }
  }

  close(file_descriptor);
  return true;
}

//【】chmod
bool FileSystem::chmod(const std::string &path, int mode) {
  // chmod 修改目标 inode 的 mode 位；它不是递归命令，只影响指定文件/目录本身。
  // mode 的三位八进制数分别对应 owner/group/other，每一位中的 4/2/1 表示 r/w/x。
  // 对目录而言，r/w/x 的含义会在 requireDirectoryAccess/AccessControl 中进一步解释。
  int inode_id = PathResolver::instance().resolve(path.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
    return false;
  }
  if (!AccessControl::instance().canChangeMode(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (mode < 0 || mode > 0777) {
    fprintf(stderr, "权限模式错误\n");
    return false;
  }

  VirtualDisk::instance().inodeAt(inode_id)->mode = mode;
  VirtualDisk::instance().flushInode(inode_id);
  return true;
}

//【】chgrp
bool FileSystem::chgrp(const std::string &path, const std::string &group) {
  // chgrp 修改 inode 的所属组，权限检查集中在 AccessControl::canChangeGroup。
  int inode_id = PathResolver::instance().resolve(path.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
    return false;
  }
  if (!AccessControl::instance().canChangeGroup(inode_id, group)) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  UserManager::instance().setGroupName(inode_id, group);
  VirtualDisk::instance().flushInode(inode_id);
  return true;
}




//【】stat：查看 inode 信息
bool FileSystem::stat(const std::string &path) {
  // 【验收讲解】stat 是观察 UNIX-like inode 性质的窗口：
  // 同一个 inode 可能有多个名字（硬链接），inode 中保存 owner/group/mode/length/link_count，
  // address[] 和各级索引块编号能证明本项目不是 FAT 链，而是 inode 混合索引。
  int entry_index = -1;
  int parent = -1;

  //1 解析路径并找到 inode
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  std::string name = inode_id == VirtualDisk::instance().superBlockAt()->root_dir_id ? "/" : "";
  if (entry_index >= 0) {
    // 文件名来自父目录项；inode 本身只保存属性和块地址，不保存“自己叫什么”。
    dirEntry entry;
    //如果不是根目录，会读取父目录中的目录项：
    //（因为 inode 本身不保存文件名，所以 stat 要显示名字时，需要从父目录目录项里取。）
    if (DirectoryStore::instance().read(parent, entry_index, &entry)) {
      name = entry.file_name;
    }
  }

  //2 打印 inode 元信息
  fprintf(stdout, "+-------------------------- inode stat ----------------------------+\n");
  fprintf(stdout, "[type]%s [name]%s [inode]%d\n", fileTypeName(node->type), name.c_str(), node->id);
  fprintf(stdout, "[owner]%s [group]%s [mode]%03o\n", node->owner_name, node->group_name, node->mode);
  fprintf(stdout, "[size]%d [link]%d\n", node->length, node->link_count);

  //3 打印直接块
  // 直接块直接保存在直接索引 inode.address[0..6] 中，小文件通常只显示 direct。
  std::vector<int> direct_blocks;
  for (int i = 0; i < DIRECT_INDEX_COUNT; ++i) {
    if (node->address[i] > 0) {
      direct_blocks.push_back(node->address[i]);
    }
  }
  printBlockList("direct", direct_blocks);

  //4 打印一级、二级、三级间接索引
  if (node->type == FILE_TYPE) {
    fprintf(stdout, "[single]%d\n", node->address[SINGLE_INDEX_SLOT]);
    if (node->address[SINGLE_INDEX_SLOT] > 0) {
      // 一级间接块中保存的是数据块编号数组；stat 展开它便于验收观察大文件索引。
      std::vector<int> index_blocks;
      std::vector<int> data_blocks;
      collectIndirectBlocks(node->address[SINGLE_INDEX_SLOT], 1, &index_blocks, &data_blocks);
      printBlockList("single_data", data_blocks);
    }

    fprintf(stdout, "[double]%d\n", node->address[DOUBLE_INDEX_SLOT]);
    if (node->address[DOUBLE_INDEX_SLOT] > 0) {
      // 二级间接块先指向下一级索引块，再由下一级索引块指向数据块。
      std::vector<int> index_blocks;
      std::vector<int> data_blocks;
      collectIndirectBlocks(node->address[DOUBLE_INDEX_SLOT], 2, &index_blocks, &data_blocks);
      if (!index_blocks.empty()) {
        index_blocks.erase(index_blocks.begin());
      }
      printBlockList("double_index", index_blocks);
      printBlockList("double_data", data_blocks);
    }

    fprintf(stdout, "[triple]%d\n", node->address[TRIPLE_INDEX_SLOT]);
    if (node->address[TRIPLE_INDEX_SLOT] > 0) {
      // 三级间接槽位保留完整混合索引结构；受当前 50MB 文件卷大小限制，通常不会被大量使用。
      std::vector<int> index_blocks;
      std::vector<int> data_blocks;
      collectIndirectBlocks(node->address[TRIPLE_INDEX_SLOT], 3, &index_blocks, &data_blocks);
      if (!index_blocks.empty()) {
        index_blocks.erase(index_blocks.begin());
      }
      printBlockList("triple_index", index_blocks);
      printBlockList("triple_data", data_blocks);
    }
  } else {
    fprintf(stdout, "[single]N/A\n");
    fprintf(stdout, "[double]N/A\n");
    fprintf(stdout, "[triple]N/A\n");
  }
  fprintf(stdout, "+------------------------------------------------------------------+\n");
  return true;
}

// df/free 的展示逻辑下沉到 VolumeManager：
// 那里会从 inode 位图和数据块空闲结构实时统计空间，而不是使用缓存计数。
void FileSystem::showDiskUsage() { VolumeManager::instance().showUsage(); }

std::string FileSystem::currentDirectoryName() const {
  return PathResolver::instance().currentDirectoryName();
}

std::string FileSystem::currentPath() const { return PathResolver::instance().currentPath(); }
