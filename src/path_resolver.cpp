#include <stdio.h>
#include <string.h>
#include <list>
#include <string>
#include <vector>
#include "access_control.h"
#include "directory_store.h"
#include "path_resolver.h"
#include "session.h"
#include "virtual_disk.h"


//【模块作用】不保存目录树，而是拿着路径字符串，借助 DirectoryStore::find() 一层一层走目录。
//比如：
// /usr1/docs/a.txt
// 从 root inode 开始
//   ↓ find(root, "usr1")
// 得到 usr1 inode
//   ↓ find(usr1, "docs")
// 得到 docs inode
//   ↓ find(docs, "a.txt")
// 得到 a.txt inode
PathResolver &PathResolver::instance() {
  static PathResolver resolver;
  return resolver;
}

// 【模块定位】PathResolver 负责把用户输入的路径字符串解析为 inode 编号。
// 它不读写普通文件内容，也不分配 inode/数据块；它只沿着目录文件中的 dirEntry 逐级查找。
// 绝对路径从 superBlock.root_dir_id 开始，相对路径从 Session.currentDirectory 开始。
// 它集中处理 "."、".." 和目录 x 权限，避免 mkdir/read/link 等命令各自写一套路径逻辑。

//1 initializeCurrentDirectory()：保证当前目录存在
void PathResolver::initializeCurrentDirectory() const {
  Session &session = Session::instance();
  if (session.currentDirectory() < 0) {
    // 新 Session 或刚 mount 后如果还没有当前目录，就以 superBlock 中的根目录 inode 为起点。
    session.setCurrentDirectory(VirtualDisk::instance().superBlockAt()->root_dir_id);
  }
}

//查权限
bool PathResolver::requireTraversal(int inode_id) const {
  // 路径解析过程中的“穿越目录”需要目录 x 权限。
  // 注意：这里只判断能否经过该目录，不等于判断最终文件能否 read/write。
  if (!AccessControl::instance().canAccessDirectory(inode_id, 01)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  return true;
}

//2 split()：把路径拆成路径分量
//把：a/b/c
// 拆成：["a", "b", "c"]
std::vector<std::string> PathResolver::split(const char *path) const {
  std::vector<std::string> parts;
  std::string text = path == nullptr ? "" : path;
  std::string current;

  // 【】连续斜杠会自然折叠为空组件，例如 /a//b 与 /a/b 等价。
  for (char ch : text) {
    if (ch == '/') {
      if (!current.empty()) {
        parts.push_back(current);
        current.clear();
      }
    } else {
      current.push_back(ch);
    }
  }

  if (!current.empty()) {
    parts.push_back(current);
  }
  return parts;
}

//4 parentOf()：通过 parent_inode 找父目录
int PathResolver::parentOf(int inode_id) const {
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  if (inode_id == root) {
    // 根目录的父目录仍视为根目录，便于处理 /.. 这类路径。
    return root;
  }

  // 本项目没有真实保存 ".." 目录项，父目录关系来自 inode.parent_inode。
  int parent = VirtualDisk::instance().inodeAt(inode_id)->parent_inode;
  return parent > 0 ? parent : root;
}

bool PathResolver::isAncestorOrSelf(int ancestor_inode, int inode_id) const {
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  int current = inode_id;

  // 用于阻止把目录重命名到自己的子目录中形成环。
  // guard 是防御性上限，避免磁盘损坏时陷入无限循环。
  for (int guard = 0; guard < MAX_INODE_NUMBER; ++guard) {
    if (current == ancestor_inode) {
      return true;
    }
    if (current == root) {
      return false;
    }

    int parent = parentOf(current);
    if (parent <= 0 || parent == current) {
      return false;
    }
    current = parent;
  }

  return true;
}

//5 【】resolve
// 【验收讲解】路径解析的作用是把用户输入的字符串路径转化为 inode 号。
// 例如 /usr1/a.txt 会从根目录开始，先在根目录的数据块中查找 usr1，
// 得到 usr1 的 inode 后，再进入 usr1 目录查找 a.txt。
// 因此多级目录不是靠特殊结构实现的，而是靠“目录文件 + 目录项”逐层查找实现的。
int PathResolver::resolve(const char *path, int *entry_index, int *parent_inode) const {
  initializeCurrentDirectory();
  if (path == nullptr || strlen(path) == 0) {
    return -1;
  }

  std::string text = path;
  while (text.size() > 1 && text.back() == '/') {
    text.pop_back();
  }

  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  
  //1 处理根目录 / 。如果路径就是 /，直接返回超级块中记录的根目录 inode。
  if (text == "/") {
    // 根目录没有父目录项位置，entry_index 用 -1 表示“不是通过父目录项找到的普通对象”。
    if (entry_index != nullptr) {
      *entry_index = -1;
    }
    if (parent_inode != nullptr) {
      *parent_inode = root;
    }
    return root;
  }

  //2 绝对路径和相对路径的起点不同
  // 绝对路径（以 / 开头）从 root 开始，
  //相对路径（不以 / 开头）从当前会话目录开始。
  // 【答辩可讲】当前目录保存在 Session 中，所以不同终端的相对路径起点可以不同。
  int current = text.front() == '/' ? root : Session::instance().currentDirectory();
  int last_parent = -1;
  int last_entry = -1;
  std::vector<std::string> parts = split(text.c_str());

    //3 逐级解析普通路径分量
    //resolve() 不是查一张全局路径表，而是从起点目录开始，每一级都调用 DirectoryStore::find() 在当前目录文件中查找下一级名字。
    //只要中间某一级不是目录，或者没有 x 权限，解析就失败。
    //这样多级目录是由目录文件一层一层连接出来的。
  for (size_t i = 0; i < parts.size(); ++i) {
    const std::string &part = parts[i];
    bool is_last = i + 1 == parts.size();

    if (part == ".") {
      // "." 表示当前目录。本项目没有把 "." 作为真实目录项写入磁盘，
      // 而是在路径解析时动态解释，这是为了减少目录维护复杂度。
      continue;
    }

    if (part == "..") {
      // ".." 不实际存储在目录文件中，而是由 inode.parent_inode 合成。
      if (!requireTraversal(current)) {
        return -1;
      }
      last_parent = current;
      last_entry = -1;
      current = parentOf(current);
      continue;
    }

    if (!requireTraversal(current)) {
      return -1;
    }
    // 普通路径分量必须在当前目录文件的 dirEntry 数组中查找。
    // 找到的 next 就是下一层目录或最终文件的 inode 号。
    int position = -1;
    int next = DirectoryStore::instance().find(current, part.c_str(), &position);
    if (next < 0) {
      return -1;
    }
    if (!is_last && VirtualDisk::instance().inodeAt(next)->type != DIR_TYPE) {
      // 中间路径分量必须是目录；例如 /a/b/c 中 a、b 都要能继续向下查找。
      return -1;
    }

    last_parent = current;
    last_entry = position;
    current = next;
  }

  if (entry_index != nullptr) {
    *entry_index = last_entry;
  }
  if (parent_inode != nullptr) {
    *parent_inode = last_parent;
  }
  return current;
}

//resolveParent()：找父目录 + 最后一级名字
//resolve() 用于目标已经存在的路径，返回目标 inode；
//resolveParent() 用于 create、mkdir、link、move 等需要插入目录项的操作，它返回父目录 inode 和最后一级名字。
bool PathResolver::resolveParent(const char *path, int *parent_inode, std::string *name) const {
  // 【验收讲解】resolveParent 服务 create/mkdir/link/rename 等命令。
  // 这些命令通常不是只找最终 inode，而是要修改父目录里的 dirEntry：
  // create/link 要插入新目录项，rename/move/delete 要定位父目录和目录项下标。
  initializeCurrentDirectory();
  if (path == nullptr || strlen(path) == 0 || parent_inode == nullptr || name == nullptr) {
    return false;
  }

  std::string text = path;
  while (text.size() > 1 && text.back() == '/') {
    text.pop_back();
  }

  std::vector<std::string> parts = split(text.c_str());
  if (parts.empty()) {
    return false;
  }

  // resolveParent 专门服务 create/mkdir/link/rename 等“需要父目录 + 新名字”的命令。
  // 创建文件/目录的本质是“在父目录文件中插入一个新 dirEntry”，
  // 所以必须先得到父目录 inode，再保留最后一个路径分量作为新名字。
  *name = parts.back();
  if (*name == "." || *name == ".." || name->empty()) {
    return false;
  }

  int directory =
      text.front() == '/' ? VirtualDisk::instance().superBlockAt()->root_dir_id
                          : Session::instance().currentDirectory();
  for (size_t i = 0; i + 1 < parts.size(); ++i) {
    const std::string &part = parts[i];
    if (part == ".") {
      continue;
    }

    if (part == "..") {
      if (!requireTraversal(directory)) {
        return false;
      }
      directory = parentOf(directory);
      continue;
    }

    if (!requireTraversal(directory)) {
      return false;
    }

    int next = DirectoryStore::instance().find(directory, part.c_str());
    if (next < 0 || VirtualDisk::instance().inodeAt(next)->type != DIR_TYPE) {
      return false;
    }
    // 每一级都是“当前目录文件中查名字 -> 得到下一层 inode”。
    directory = next;
  }

  *parent_inode = directory;
  return true;
}

std::string PathResolver::currentDirectoryName() const {
  // 当前目录名也不是 inode 自带字段，而是通过父目录中的 dirEntry 反查出来。
  initializeCurrentDirectory();
  int current = Session::instance().currentDirectory();
  if (current == VirtualDisk::instance().superBlockAt()->root_dir_id) {
    return "/";
  }
  return DirectoryStore::instance().nameForInode(parentOf(current), current);
}

//currentPath()：当前路径是动态反推出来的
//
std::string PathResolver::currentPath() const {
  // currentPath 用于命令提示符。它沿 parent_inode 一路向上，再反向拼接目录名。
  // 这也说明本项目的多级目录来自 inode 父指针和目录项，而不是额外维护一棵内存树。
  initializeCurrentDirectory();
  int current = Session::instance().currentDirectory();
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;

  if (VirtualDisk::instance().inodeAt(current)->parent_inode <= 0 && current != root) {
    return "";
  }

  // 当前路径不是缓存字符串，而是沿 parent_inode 反向追溯并通过父目录查名字。
  // 如果某个父子关系已经不存在，返回空串让 CommandShell 要求重新登录。
  std::list<std::string> parts;
  for (int guard = 0; current != root && guard < MAX_INODE_NUMBER; ++guard) {
    inode *node = VirtualDisk::instance().inodeAt(current);
    std::string name = DirectoryStore::instance().nameForInode(node->parent_inode, current);
    if (name.empty()) {
      return "";
    }
    parts.push_front(name);
    current = node->parent_inode;
  }
  if (current != root) {
    return "";
  }

  std::string path = parts.empty() ? "/" : "";
  for (const std::string &part : parts) {
    path += "/" + part;
  }
  return path;
}
