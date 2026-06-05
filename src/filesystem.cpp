#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <algorithm>
#include <sstream>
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
  std::vector<dirEntry> entries;
  int count = DirectoryStore::instance().entryCount(directory_inode);
  for (int i = 0; i < count; ++i) {
    dirEntry entry{};
    if (!DirectoryStore::instance().read(directory_inode, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == USER_TYPE) {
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
    return;
  }

  std::string child_prefix = is_root ? "" : prefix + (is_last ? "    " : "|   ");
  if (!AccessControl::instance().canAccessDirectory(inode_id, 04) ||
      !AccessControl::instance().canAccessDirectory(inode_id, 01)) {
    fprintf(stdout, "%s`-- [permission denied]\n", child_prefix.c_str());
    return;
  }

  std::vector<dirEntry> entries = visibleEntries(inode_id);
  for (size_t i = 0; i < entries.size(); ++i) {
    printTreeNode(entries[i].file_id, entries[i].file_name, child_prefix, i + 1 == entries.size(),
                  false, depth + 1);
  }
}

void appendTreeNode(int inode_id, const std::string &name, const std::string &prefix, bool is_last,
                    bool is_root, int depth, std::ostringstream *output) {
  if (inode_id <= 0 || depth > MAX_INODE_NUMBER || output == nullptr) {
    return;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (!is_root) {
    *output << prefix << (is_last ? "`-- " : "|-- ") << treeNodeName(name, node) << '\n';
  } else {
    *output << treeNodeName(name, node) << '\n';
  }

  if (node->type != DIR_TYPE) {
    return;
  }

  std::string child_prefix = is_root ? "" : prefix + (is_last ? "    " : "|   ");
  if (!AccessControl::instance().canAccessDirectory(inode_id, 04) ||
      !AccessControl::instance().canAccessDirectory(inode_id, 01)) {
    *output << child_prefix << "`-- [permission denied]\n";
    return;
  }

  std::vector<dirEntry> entries = visibleEntries(inode_id);
  for (size_t i = 0; i < entries.size(); ++i) {
    appendTreeNode(entries[i].file_id, entries[i].file_name, child_prefix,
                   i + 1 == entries.size(), false, depth + 1, output);
  }
}

std::string displayNameForPath(const std::string &target, int inode_id) {
  int root = VirtualDisk::instance().superBlockAt()->root_dir_id;
  if (inode_id == root) {
    return "/";
  }
  if (target == "." || target.empty()) {
    return PathResolver::instance().currentDirectoryName();
  }

  int entry_index = -1;
  int parent = -1;
  if (PathResolver::instance().resolve(target.c_str(), &entry_index, &parent) > 0 &&
      entry_index >= 0) {
    dirEntry entry{};
    if (DirectoryStore::instance().read(parent, entry_index, &entry)) {
      return entry.file_name;
    }
  }
  return target;
}

}  // namespace

FileSystem &FileSystem::instance() {
  static FileSystem file_system;
  return file_system;
}

void FileSystem::initializeCurrentDirectory() const {
  Session &session = Session::instance();
  if (session.currentDirectory() < 0) {
    session.setCurrentDirectory(VirtualDisk::instance().superBlockAt()->root_dir_id);
  }
}

bool FileSystem::requireDirectoryAccess(int inode_id, int access, bool report) const {
  initializeCurrentDirectory();
  if (!AccessControl::instance().canAccessDirectory(inode_id, access)) {
    if (report) {
      fprintf(stderr, "无权限\n");
    }
    return false;
  }
  return true;
}

int FileSystem::inodeForPath(const std::string &path, int *entry_index, int *parent_inode) const {
  int inode_id = PathResolver::instance().resolve(path.c_str(), entry_index, parent_inode);
  if (inode_id < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
  }
  return inode_id;
}

bool FileSystem::readDirectory(int inode_id, int *length, int *files) const {
  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (length == nullptr || files == nullptr || node->type != DIR_TYPE ||
      !requireDirectoryAccess(inode_id, 04)) {
    if (length != nullptr) {
      *length = 0;
    }
    return false;
  }

  *length = DirectoryStore::instance().entryCount(inode_id);
  for (int i = 0; i < *length; ++i) {
    dirEntry entry{};
    files[i] = DirectoryStore::instance().read(inode_id, i, &entry) ? entry.file_id : -1;
  }
  return true;
}

bool FileSystem::changeToDirectory(const std::string &path) {
  int inode_id = PathResolver::instance().resolve(path.c_str());
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type != DIR_TYPE) {
    fprintf(stderr, "无此目录\n");
    return false;
  }
  if (!requireDirectoryAccess(inode_id, 01)) {
    return false;
  }

  Session::instance().setCurrentDirectory(inode_id);
  return true;
}

bool FileSystem::changeToParentDirectory() {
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
  int current = Session::instance().currentDirectory();
  if (!requireDirectoryAccess(current, 04)) {
    return;
  }

  int entries = DirectoryStore::instance().entryCount(current);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry{};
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

bool FileSystem::listDirectoryEntries(std::vector<DirectoryEntryInfo> *entries) const {
  if (entries == nullptr) {
    return false;
  }
  entries->clear();

  int current = Session::instance().currentDirectory();
  if (!requireDirectoryAccess(current, 04)) {
    return false;
  }

  int count = DirectoryStore::instance().entryCount(current);
  for (int i = 0; i < count; ++i) {
    dirEntry entry{};
    if (!DirectoryStore::instance().read(current, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == USER_TYPE) {
      continue;
    }

    DirectoryEntryInfo info;
    info.name = entry.file_name;
    info.type = fileTypeName(node->type);
    info.owner = node->owner_name;
    info.group = node->group_name;
    info.mode = node->mode;
    info.size = node->length;
    info.inode = node->id;
    info.link_count = node->link_count;
    entries->push_back(info);
  }
  return true;
}

bool FileSystem::printTree(const std::string &path) {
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

  printTreeNode(inode_id, displayNameForPath(target, inode_id), "", true, true, 0);
  return true;
}

bool FileSystem::treeText(const std::string &path, std::string *text) const {
  if (text == nullptr) {
    return false;
  }
  text->clear();

  initializeCurrentDirectory();
  std::string target = path.empty() ? "." : path;
  int inode_id = PathResolver::instance().resolve(target.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  std::ostringstream output;
  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (node->type != DIR_TYPE) {
    appendTreeNode(inode_id, target, "", true, true, 0, &output);
  } else {
    appendTreeNode(inode_id, displayNameForPath(target, inode_id), "", true, true, 0, &output);
  }
  *text = output.str();
  return true;
}

int FileSystem::openFile(const std::string &path, const std::string &mode) {
  int inode_id = inodeForPath(path);
  if (inode_id < 0) {
    return 0;
  }

  int open_mode = 0;
  if (mode.empty() || mode == "rw") {
    open_mode = OPEN_READ | OPEN_WRITE;
  } else if (mode == "r") {
    open_mode = OPEN_READ;
  } else if (mode == "w" || mode == "a") {
    open_mode = OPEN_WRITE;
  } else {
    fprintf(stderr, "打开模式错误，支持r/w/rw/a\n");
    return 0;
  }

  if (Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "文件已打开。\n");
    return inode_id;
  }
  Session::instance().openFile(inode_id, open_mode);
  return inode_id;
}

bool FileSystem::closeFile(const std::string &path) {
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
  int inode_id = inodeForPath(path);
  if (inode_id <= 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "文件不是文件类型。\n");
    return false;
  }
  return FileService::instance().append(inode_id, static_cast<int>(content.size()), content.c_str()) ==
         static_cast<int>(content.size());
}

bool FileSystem::writeFile(const std::string &path, int position, const std::string &content) {
  int inode_id = inodeForPath(path);
  if (inode_id <= 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "文件未打开或不是文件类型。\n");
    return false;
  }
  return FileService::instance().write(inode_id, position, static_cast<int>(content.size()),
                                       content.c_str()) == static_cast<int>(content.size());
}

void FileSystem::readFile(const std::string &path) {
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

bool FileSystem::readFileContent(const std::string &path, std::string *content) {
  if (content == nullptr) {
    return false;
  }
  content->clear();

  int inode_id = inodeForPath(path);
  if (inode_id < 0) {
    fprintf(stderr, "读取出错\n");
    return false;
  }
  if (!Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "未打开\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  std::vector<char> buffer(BLOCK_SIZE);
  for (int total = 0; total < node->length;) {
    int chunk = std::min(BLOCK_SIZE, node->length - total);
    int length = FileService::instance().read(inode_id, total, chunk, buffer.data());
    if (length <= 0) {
      return false;
    }
    content->append(buffer.data(), static_cast<size_t>(length));
    total += length;
  }
  return true;
}

bool FileSystem::load(const std::string &local_path, const std::string &destination) {
  int file_descriptor = ::open(local_path.c_str(), O_RDONLY);
  if (file_descriptor < 0) {
    fprintf(stderr, "不存在文件%s\n", local_path.c_str());
    return false;
  }

  int inode_id = inodeForPath(destination);
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type != FILE_TYPE) {
    fprintf(stderr, "不存在文件%s\n", destination.c_str());
    close(file_descriptor);
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    close(file_descriptor);
    return false;
  }
  if (!Session::instance().isOpen(inode_id)) {
    fprintf(stderr, "未打开\n");
    close(file_descriptor);
    return false;
  }

  std::vector<char> buffer(BLOCK_SIZE);
  while (true) {
    ssize_t length = read(file_descriptor, buffer.data(), buffer.size());
    if (length == 0) {
      break;
    }
    if (length < 0) {
      if (errno == EINTR) {
        continue;
      }
      fprintf(stderr, "读取本地文件失败\n");
      close(file_descriptor);
      return false;
    }
    if (FileService::instance().append(inode_id, static_cast<int>(length), buffer.data()) !=
        length) {
      fprintf(stderr, "导入文件失败\n");
      close(file_descriptor);
      return false;
    }
  }

  close(file_descriptor);
  return true;
}

bool FileSystem::chmod(const std::string &path, int mode) {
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

bool FileSystem::chgrp(const std::string &path, const std::string &group) {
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

bool FileSystem::stat(const std::string &path) {
  FileInfo info;
  if (!statInfo(path, &info)) {
    return false;
  }

  fprintf(stdout, "[type]%s [name]%s [inode]%d\n", info.type.c_str(), info.name.c_str(), info.inode);
  fprintf(stdout, "[owner]%s [group]%s [mode]%03o\n", info.owner.c_str(), info.group.c_str(),
          info.mode);
  fprintf(stdout, "[size]%d [link]%d\n", info.size, info.link_count);
  printBlockList("direct", info.direct_blocks);

  if (info.type == "FILE") {
    fprintf(stdout, "[single]%d\n", info.single_index);
    printBlockList("single_data", info.single_data_blocks);
    fprintf(stdout, "[double]%d\n", info.double_index);
    printBlockList("double_index", info.double_index_blocks);
    printBlockList("double_data", info.double_data_blocks);
    fprintf(stdout, "[triple]%d\n", info.triple_index);
    printBlockList("triple_index", info.triple_index_blocks);
    printBlockList("triple_data", info.triple_data_blocks);
  } else {
    fprintf(stdout, "[single]N/A\n");
    fprintf(stdout, "[double]N/A\n");
    fprintf(stdout, "[triple]N/A\n");
  }
  return true;
}

bool FileSystem::statInfo(const std::string &path, FileInfo *info) {
  if (info == nullptr) {
    return false;
  }
  *info = FileInfo{};

  int entry_index = -1;
  int parent = -1;
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  info->name = inode_id == VirtualDisk::instance().superBlockAt()->root_dir_id ? "/" : "";
  if (entry_index >= 0) {
    dirEntry entry{};
    if (DirectoryStore::instance().read(parent, entry_index, &entry)) {
      info->name = entry.file_name;
    }
  }

  info->type = fileTypeName(node->type);
  info->owner = node->owner_name;
  info->group = node->group_name;
  info->mode = node->mode;
  info->size = node->length;
  info->inode = node->id;
  info->link_count = node->link_count;

  for (int i = 0; i < DIRECT_INDEX_COUNT; ++i) {
    if (node->address[i] > 0) {
      info->direct_blocks.push_back(node->address[i]);
    }
  }

  if (node->type != FILE_TYPE) {
    return true;
  }

  info->single_index = node->address[SINGLE_INDEX_SLOT];
  if (info->single_index > 0) {
    std::vector<int> single_indices;
    collectIndirectBlocks(info->single_index, 1, &single_indices, &info->single_data_blocks);
  }

  info->double_index = node->address[DOUBLE_INDEX_SLOT];
  if (info->double_index > 0) {
    std::vector<int> indices;
    collectIndirectBlocks(info->double_index, 2, &indices, &info->double_data_blocks);
    if (!indices.empty()) {
      indices.erase(indices.begin());
    }
    info->double_index_blocks = std::move(indices);
  }

  info->triple_index = node->address[TRIPLE_INDEX_SLOT];
  if (info->triple_index > 0) {
    std::vector<int> indices;
    collectIndirectBlocks(info->triple_index, 3, &indices, &info->triple_data_blocks);
    if (!indices.empty()) {
      indices.erase(indices.begin());
    }
    info->triple_index_blocks = std::move(indices);
  }

  return true;
}

void FileSystem::showDiskUsage() { VolumeManager::instance().showUsage(); }

std::string FileSystem::currentDirectoryName() const {
  return PathResolver::instance().currentDirectoryName();
}

std::string FileSystem::currentPath() const { return PathResolver::instance().currentPath(); }
