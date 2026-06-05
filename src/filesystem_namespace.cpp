#include <stdio.h>
#include <algorithm>
#include <string>
#include <vector>
#include "access_control.h"
#include "directory_store.h"
#include "file_store.h"
#include "filesystem.h"
#include "path_resolver.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"

bool FileSystem::createFile(const std::string &path, const std::string &initial_content) {
  int parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(path.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "当前目录已经有%s\n", name.c_str());
    return false;
  }
  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  int inode_id =
      FileStore::instance().create(FILE_TYPE, name.c_str(),
                                   UserManager::instance().currentUser().user_name);
  if (inode_id <= 0) {
    return false;
  }
  if (!DirectoryStore::instance().insert(
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(inode_id);
    return false;
  }

  if (!initial_content.empty() &&
      FileStore::instance().rawWrite(inode_id, 0, static_cast<int>(initial_content.size()),
                                     initial_content.c_str()) !=
          static_cast<int>(initial_content.size())) {
    fprintf(stderr, "初始化文件内容失败\n");
    deleteFile(path);
    return false;
  }
  return true;
}

bool FileSystem::createDirectory(const std::string &path) {
  int parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(path.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "目录下已存在相同名字\n");
    return false;
  }
  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  int inode_id = FileStore::instance().create(DIR_TYPE, name.c_str(),
                                               UserManager::instance().currentUser().user_name);
  if (inode_id < 0) {
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  node->parent_inode = parent;
  if (!DirectoryStore::instance().insert(
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(inode_id);
    return false;
  }
  VirtualDisk::instance().flushInode(node->id);
  return true;
}

bool FileSystem::deleteFile(const std::string &path) {
  int entry_index = -1;
  int parent = -1;
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  if (inode_id < 0 || entry_index < 0 ||
      VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "不存在的文件。\n");
    return true;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  int count = --node->link_count;
  if (!DirectoryStore::instance().clear(parent, entry_index)) {
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }

  if (count == 0) {
    FileStore::instance().remove(node->id);
    Session::instance().closeFile(inode_id);
    fprintf(stdout, "删除文件%s\n", path.c_str());
  } else {
    fprintf(stdout, "删除链接%s %d\n", path.c_str(), node->id);
    VirtualDisk::instance().flushInode(node->id);
  }
  return true;
}

bool FileSystem::validateDirectoryTree(int inode_id) const {
  if (!requireDirectoryAccess(inode_id, 02 | 01)) {
    return false;
  }

  inode *directory = VirtualDisk::instance().inodeAt(inode_id);
  if (directory->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  int entries = DirectoryStore::instance().entryCount(inode_id);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (!DirectoryStore::instance().read(inode_id, i, &entry) || entry.file_id <= 0 ||
        VirtualDisk::instance().inodeAt(entry.file_id)->type == USER_TYPE) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (!AccessControl::instance().canManage(node->id) ||
        (node->type == DIR_TYPE && !validateDirectoryTree(node->id))) {
      return false;
    }
  }
  return true;
}

bool FileSystem::removeDirectoryContents(int inode_id) {
  int entries = DirectoryStore::instance().entryCount(inode_id);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (!DirectoryStore::instance().read(inode_id, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == DIR_TYPE) {
      removeDirectoryContents(node->id);
      DirectoryStore::instance().clear(inode_id, i);
      FileStore::instance().remove(node->id);
    } else {
      DirectoryStore::instance().clear(inode_id, i);

      int count = --node->link_count;
      if (count == 0) {
        FileStore::instance().remove(node->id);
        Session::instance().closeFile(node->id);
      } else {
        VirtualDisk::instance().flushInode(node->id);
      }
    }
  }
  return true;
}

bool FileSystem::deleteDirectory(const std::string &path) {
  int entry_index = -1;
  int parent = -1;
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  if (inode_id < 0 || entry_index < 0) {
    fprintf(stderr, "目录不存在\n");
    return true;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (!validateDirectoryTree(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (PathResolver::instance().isAncestorOrSelf(inode_id,
                                                Session::instance().currentDirectory())) {
    fprintf(stderr, "不能删除当前目录或其上级目录\n");
    return false;
  }

  inode *directory = VirtualDisk::instance().inodeAt(inode_id);
  if (directory->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  removeDirectoryContents(inode_id);
  if (!DirectoryStore::instance().clear(parent, entry_index)) {
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }
  VirtualDisk::instance().flushInode(directory->id);
  return FileStore::instance().remove(inode_id);
}

bool FileSystem::rename(const std::string &source, const std::string &destination) {
  int source_entry = -1;
  int source_parent = -1;
  int inode_id = PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (!requireDirectoryAccess(source_parent, 02 | 01)) {
    return false;
  }

  int destination_parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(destination.c_str(), &destination_parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(destination_parent, name.c_str()) >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }
  if (name.size() >= MAX_NAME_LENGTH) {
    fprintf(stderr, "文件名过长\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (source_parent != destination_parent) {
    if (node->type == DIR_TYPE &&
        PathResolver::instance().isAncestorOrSelf(inode_id, destination_parent)) {
      fprintf(stderr, "目录不能移动到自身或子目录\n");
      return false;
    }

    int destination_entry = -1;
    dirEntry entry = DirectoryStore::instance().makeEntry(inode_id, name.c_str());
    if (!DirectoryStore::instance().insert(destination_parent, entry, &destination_entry)) {
      fprintf(stderr, "目录空间不足\n");
      return false;
    }
    if (!DirectoryStore::instance().clear(source_parent, source_entry)) {
      DirectoryStore::instance().clear(destination_parent, destination_entry);
      fprintf(stderr, "目录项删除失败\n");
      return false;
    }
    if (node->type == DIR_TYPE) {
      node->parent_inode = destination_parent;
    }
  } else if (source_entry >= 0 &&
             !DirectoryStore::instance().write(
                 source_parent, source_entry,
                 DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录项写入失败\n");
    return false;
  }

  VirtualDisk::instance().flushInode(node->id);
  return true;
}

bool FileSystem::link(const std::string &source, const std::string &destination) {
  int inode_id = PathResolver::instance().resolve(source.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  int parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(destination.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (node->type != FILE_TYPE) {
    fprintf(stderr, "暂不支持该类型链接\n");
    return false;
  }
  if (!DirectoryStore::instance().insert(
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    return false;
  }

  ++node->link_count;
  VirtualDisk::instance().flushInode(node->id);
  return true;
}

bool FileSystem::copy(const std::string &source, const std::string &destination_directory) {
  int source_entry = -1;
  int source_parent = -1;
  int source_inode =
      PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (source_inode < 0 || VirtualDisk::instance().inodeAt(source_inode)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  int destination_inode = PathResolver::instance().resolve(destination_directory.c_str());
  if (destination_inode < 0 ||
      VirtualDisk::instance().inodeAt(destination_inode)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_inode, 02 | 01)) {
    return false;
  }

  dirEntry source_directory_entry;
  if (source_entry < 0 ||
      !DirectoryStore::instance().read(source_parent, source_entry, &source_directory_entry)) {
    fprintf(stderr, "源目录项读取失败\n");
    return false;
  }

  inode *source_node = VirtualDisk::instance().inodeAt(source_inode);
  if (source_node->type != FILE_TYPE) {
    fprintf(stderr, "暂不支持该类型复制\n");
    return false;
  }
  if (DirectoryStore::instance().find(destination_inode, source_directory_entry.file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  int destination_file = FileStore::instance().create(
      FILE_TYPE, source_directory_entry.file_name, UserManager::instance().currentUser().user_name);
  if (destination_file <= 0) {
    return false;
  }
  if (!AccessControl::instance().canRead(source_node->id)) {
    fprintf(stderr, "无权限\n");
    FileStore::instance().remove(destination_file);
    return false;
  }

  std::vector<char> buffer(BLOCK_SIZE);
  for (int offset = 0; offset < source_node->length;) {
    int chunk = std::min(BLOCK_SIZE, source_node->length - offset);
    int read_size = FileStore::instance().rawRead(source_node->id, offset, chunk, buffer.data());
    if (read_size != chunk ||
        FileStore::instance().rawWrite(destination_file, offset, read_size, buffer.data()) !=
            read_size) {
      fprintf(stderr, "复制文件失败\n");
      FileStore::instance().remove(destination_file);
      return false;
    }
    offset += read_size;
  }

  if (!DirectoryStore::instance().insert(
          destination_inode,
          DirectoryStore::instance().makeEntry(destination_file, source_directory_entry.file_name))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(destination_file);
    return false;
  }
  VirtualDisk::instance().flushInode(destination_file);
  VirtualDisk::instance().flushInode(source_node->id);
  return true;
}

bool FileSystem::move(const std::string &source, const std::string &destination_directory) {
  int source_entry = -1;
  int source_parent = -1;
  int inode_id = PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (!requireDirectoryAccess(source_parent, 02 | 01)) {
    return false;
  }

  int destination_inode = PathResolver::instance().resolve(destination_directory.c_str());
  if (destination_inode < 0 ||
      VirtualDisk::instance().inodeAt(destination_inode)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_inode, 02 | 01)) {
    return false;
  }

  dirEntry source_directory_entry;
  if (source_entry < 0 ||
      !DirectoryStore::instance().read(source_parent, source_entry, &source_directory_entry)) {
    fprintf(stderr, "源目录项读取失败\n");
    return false;
  }
  if (DirectoryStore::instance().find(destination_inode, source_directory_entry.file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  int destination_entry = -1;
  if (!DirectoryStore::instance().insert(
          destination_inode, DirectoryStore::instance().makeEntry(inode_id,
                                                                  source_directory_entry.file_name),
          &destination_entry)) {
    fprintf(stderr, "目录空间不足\n");
    return false;
  }
  if (!DirectoryStore::instance().clear(source_parent, source_entry)) {
    DirectoryStore::instance().clear(destination_inode, destination_entry);
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }
  return true;
}
