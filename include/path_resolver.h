#ifndef PATH_RESOLVER_H
#define PATH_RESOLVER_H

#include <string>
#include <vector>

// 【模块定位】PathResolver 把用户输入路径转成 inode 编号。
// 绝对路径从根目录 inode 开始，相对路径从 Session 当前目录开始；
// 每经过一层目录都要查 DirectoryStore 中的“名字 -> inode”目录项，并检查 x 权限。
class PathResolver {
 public:
  static PathResolver &instance();

  // resolve 返回目标 inode；可选返回目标在父目录中的目录项下标和父 inode。
  int resolve(const char *path, int *entry_index = nullptr, int *parent_inode = nullptr) const;
  // create/mkdir/link/rename 需要先解析父目录，再把新名字插入父目录。
  bool resolveParent(const char *path, int *parent_inode, std::string *name) const;

  // "." 不落盘，".." 通过 inode.parent_inode 动态解释。
  int parentOf(int inode_id) const;
  bool isAncestorOrSelf(int ancestor_inode, int inode_id) const;
  std::string currentDirectoryName() const;
  std::string currentPath() const;

 private:
  PathResolver() = default;

  void initializeCurrentDirectory() const;
  bool requireTraversal(int inode_id) const;
  std::vector<std::string> split(const char *path) const;
};

#endif
