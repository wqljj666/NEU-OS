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

PathResolver &PathResolver::instance() {
  static PathResolver resolver;
  return resolver;
}

void PathResolver::initializeCurrentDirectory() const {
  Session &session = Session::instance();
  if (session.currentDirectory() < 0) {
    session.setCurrentDirectory(VirtualDisk::instance().superBlockAt()->root_dir_id);
  }
}

bool PathResolver::requireTraversal(int inode_id) const {
  if (!AccessControl::instance().canAccessDirectory(inode_id, 01)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  return true;
}

std::vector<std::string> PathResolver::split(const char *path) const {
  std::vector<std::string> parts;
  std::string text = path == nullptr ? "" : path;
  std::string current;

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

int PathResolver::parentOf(int inode_id) const {
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  if (inode_id == root) {
    return root;
  }

  int parent = VirtualDisk::instance().inodeAt(inode_id)->parent_inode;
  return parent > 0 ? parent : root;
}

bool PathResolver::isAncestorOrSelf(int ancestor_inode, int inode_id) const {
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  int current = inode_id;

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
  if (text == "/") {
    if (entry_index != nullptr) {
      *entry_index = -1;
    }
    if (parent_inode != nullptr) {
      *parent_inode = root;
    }
    return root;
  }

  int current = text.front() == '/' ? root : Session::instance().currentDirectory();
  int last_parent = -1;
  int last_entry = -1;
  std::vector<std::string> parts = split(text.c_str());

  for (size_t i = 0; i < parts.size(); ++i) {
    const std::string &part = parts[i];
    bool is_last = i + 1 == parts.size();

    if (part == ".") {
      continue;
    }

    if (part == "..") {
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

    int position = -1;
    int next = DirectoryStore::instance().find(current, part.c_str(), &position);
    if (next < 0) {
      return -1;
    }

    if (!is_last && VirtualDisk::instance().inodeAt(next)->type != DIR_TYPE) {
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

bool PathResolver::resolveParent(const char *path, int *parent_inode, std::string *name) const {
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
    directory = next;
  }

  *parent_inode = directory;
  return true;
}

std::string PathResolver::currentDirectoryName() const {
  initializeCurrentDirectory();
  int current = Session::instance().currentDirectory();
  if (current == VirtualDisk::instance().superBlockAt()->root_dir_id) {
    return "/";
  }
  return DirectoryStore::instance().nameForInode(parentOf(current), current);
}

std::string PathResolver::currentPath() const {
  initializeCurrentDirectory();
  int current = Session::instance().currentDirectory();
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;

  if (VirtualDisk::instance().inodeAt(current)->parent_inode <= 0 && current != root) {
    return "";
  }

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
