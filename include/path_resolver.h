#ifndef PATH_RESOLVER_H
#define PATH_RESOLVER_H

#include <string>
#include <vector>

class PathResolver {
 public:
  static PathResolver &instance();

  int resolve(const char *path, int *entry_index = nullptr, int *parent_inode = nullptr) const;
  bool resolveParent(const char *path, int *parent_inode, std::string *name) const;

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
