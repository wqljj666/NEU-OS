#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <cassert>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "head.h"
#include "print.h"

int current_dir_index = -1;
std::set<int> open_file;
std::map<int, int> open_file_mode;
const char *TYPE2NAME[] = {"FILE", "DIRE", "LINK", "USER"};

static void init() {
  static bool is_init = false;
  if (is_init == false) {
    current_dir_index = GetSuperBlock()->root_dir_id;
    is_init = true;
  }
}

static bool has_dir_access(int index, int access) {
  if (index <= 0 || GetInode(index)->type != DIR_TYPE) {
    return false;
  }

  if ((access & 04) && !CanReadFile(index)) {
    return false;
  }
  if ((access & 02) && !CanWriteFile(index)) {
    return false;
  }
  if ((access & 01) && !CanExecuteFile(index)) {
    return false;
  }
  return true;
}

static bool require_dir_access(int index, int access, bool report = true) {
  init();
  if (!has_dir_access(index, access)) {
    if (report) {
      fprintf(stderr, "无权限\n");
    }
    return false;
  }
  return true;
}

static bool raw_read_dir_entry(int index, int pos, dirEntry *entry) {
  if (index <= 0 || pos < 0 || entry == nullptr) {
    return false;
  }

  inode *n = GetInode(index);
  if (n->type != DIR_TYPE) {
    return false;
  }

  int byte_pos = pos * static_cast<int>(sizeof(dirEntry));
  if (byte_pos + static_cast<int>(sizeof(dirEntry)) > n->length) {
    return false;
  }

  memset(entry, 0, sizeof(dirEntry));
  int copied = 0;
  int left = sizeof(dirEntry);
  char *dst = reinterpret_cast<char *>(entry);

  while (left > 0) {
    int block_index = byte_pos / BLOCK_SIZE;
    int offset = byte_pos % BLOCK_SIZE;
    if (block_index < 0 || block_index >= MAX_FIRST_INDEX ||
        n->first_index[block_index] <= 0) {
      return false;
    }

    int chunk = std::min(BLOCK_SIZE - offset, left);
    memcpy(dst + copied, GetBlock(n->first_index[block_index])->content + offset, chunk);
    copied += chunk;
    byte_pos += chunk;
    left -= chunk;
  }

  return true;
}

// 检查当前目录下是否有指定文件
static int has_file(int index, const char *file, int *pos = nullptr) {
  int len = 0;
  int ret = -1;
  len = GetInode(index)->length / sizeof(dirEntry);

  for (int i = 0; i < len; ++i) {
    dirEntry entry;
    if (!raw_read_dir_entry(index, i, &entry)) {
      continue;
    }

    if (entry.file_id > 0 && strcmp(entry.file_name, file) == 0) {
      ret = entry.file_id;
      if (pos != nullptr) {
        *pos = i;
      }
      break;
    }
  }

  return ret;
}

static dirEntry make_entry(int file_id, const char *file_name) {
  dirEntry entry;
  memset(&entry, 0, sizeof(entry));
  entry.file_id = file_id;
  if (file_name != nullptr) {
    strncpy(entry.file_name, file_name, MAX_NAME_LENGTH - 1);
  }
  return entry;
}

static dirEntry empty_entry() { return make_entry(-1, ""); }

static std::vector<std::string> split_path(const char *path) {
  std::vector<std::string> parts;
  std::string s = path == nullptr ? "" : path;
  std::string cur;

  for (char ch : s) {
    if (ch == '/') {
      if (!cur.empty()) {
        parts.push_back(cur);
        cur.clear();
      }
    } else {
      cur.push_back(ch);
    }
  }

  if (!cur.empty()) {
    parts.push_back(cur);
  }
  return parts;
}

static int parent_of(int index) {
  if (index == GetSuperBlock()->root_dir_id) {
    return index;
  }

  int parent = GetInode(index)->last_dir;
  return parent > 0 ? parent : GetSuperBlock()->root_dir_id;
}

static int resolve_path(const char *path, int *pos = nullptr, int *parent = nullptr) {
  init();
  if (path == nullptr || strlen(path) == 0) {
    return -1;
  }

  std::string s = path;
  while (s.size() > 1 && s.back() == '/') {
    s.pop_back();
  }

  if (s == "/") {
    if (pos != nullptr) {
      *pos = -1;
    }
    if (parent != nullptr) {
      *parent = GetSuperBlock()->root_dir_id;
    }
    return GetSuperBlock()->root_dir_id;
  }

  int cur = s.front() == '/' ? GetSuperBlock()->root_dir_id : current_dir_index;
  int last_parent = -1;
  int last_pos = -1;
  std::vector<std::string> parts = split_path(s.c_str());

  for (size_t i = 0; i < parts.size(); ++i) {
    const std::string &part = parts[i];
    bool is_last = i + 1 == parts.size();

    if (part == ".") {
      continue;
    }

    if (part == "..") {
      if (!require_dir_access(cur, 01)) {
        return -1;
      }
      last_parent = cur;
      last_pos = -1;
      cur = parent_of(cur);
      continue;
    }

    if (!require_dir_access(cur, 01)) {
      return -1;
    }

    int p = -1;
    int next = has_file(cur, part.c_str(), &p);
    if (next < 0) {
      return -1;
    }

    if (!is_last && GetInode(next)->type != DIR_TYPE) {
      return -1;
    }

    last_parent = cur;
    last_pos = p;
    cur = next;
  }

  if (pos != nullptr) {
    *pos = last_pos;
  }
  if (parent != nullptr) {
    *parent = last_parent;
  }
  return cur;
}

static bool resolve_parent(const char *path, int *parent, std::string *name) {
  init();
  if (path == nullptr || strlen(path) == 0) {
    return false;
  }

  std::string s = path;
  while (s.size() > 1 && s.back() == '/') {
    s.pop_back();
  }

  std::vector<std::string> parts = split_path(s.c_str());
  if (parts.empty()) {
    return false;
  }

  *name = parts.back();
  if (*name == "." || *name == ".." || name->empty()) {
    return false;
  }

  int dir = s.front() == '/' ? GetSuperBlock()->root_dir_id : current_dir_index;
  for (size_t i = 0; i + 1 < parts.size(); ++i) {
    const std::string &part = parts[i];
    if (part == ".") {
      continue;
    }

    if (part == "..") {
      if (!require_dir_access(dir, 01)) {
        return false;
      }
      dir = parent_of(dir);
      continue;
    }

    if (!require_dir_access(dir, 01)) {
      return false;
    }

    int next = has_file(dir, part.c_str());
    if (next < 0 || GetInode(next)->type != DIR_TYPE) {
      return false;
    }
    dir = next;
  }

  *parent = dir;
  return true;
}

bool IsOpen(int fd) { return open_file.count(fd) > 0; }

bool CanRead(int fd) {
  auto it = open_file_mode.find(fd);
  return it != open_file_mode.end() && (it->second & OPEN_READ);
}

bool CanWrite(int fd) {
  auto it = open_file_mode.find(fd);
  return it != open_file_mode.end() && (it->second & OPEN_WRITE);
}

static int parse_open_mode(const char *mode) {
  if (mode == nullptr || strlen(mode) == 0 || strcmp(mode, "rw") == 0) {
    return OPEN_READ | OPEN_WRITE;
  }

  if (strcmp(mode, "r") == 0) {
    return OPEN_READ;
  }

  if (strcmp(mode, "w") == 0 || strcmp(mode, "a") == 0) {
    return OPEN_WRITE;
  }

  fprintf(stderr, "打开模式错误，支持 r/w/rw/a\n");
  return 0;
}

// 当前用户是否有权限访问指定 inode
bool ValidateCurrent(int index) {
  return Validate(GetInode(index)->owner_name, GetCurrentUser()->user_name);
}

bool Chmod(const char *file_name, int mode) {
  int index = resolve_path(file_name);
  if (index < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
    return false;
  }

  inode *n = GetInode(index);
  if (n->type == LINK_TYPE) {
    index = n->link_inode;
    n = GetInode(index);
  }

  if (strcmp(GetCurrentUser()->user_name, "root") != 0 &&
      strcmp(GetOwnerName(index), GetCurrentUser()->user_name) != 0) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (mode < 0 || mode > 0777) {
    fprintf(stderr, "权限模式错误\n");
    return false;
  }

  SetMode(index, mode);
  PutInode(index, true);
  return true;
}

bool Chgrp(const char *file_name, const char *group) {
  int index = resolve_path(file_name);
  if (index < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
    return false;
  }

  inode *n = GetInode(index);
  if (n->type == LINK_TYPE) {
    index = n->link_inode;
    n = GetInode(index);
  }

  if (strcmp(GetCurrentUser()->user_name, "root") != 0 &&
      strcmp(GetOwnerName(index), GetCurrentUser()->user_name) != 0) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (strcmp(GetCurrentUser()->user_name, "root") != 0 &&
      !UserInGroup(GetOwnerName(index), group)) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  SetGroupName(index, group);
  PutInode(index, true);
  return true;
}

// 读取目录，写入files和len中
bool ReadDir(int index, int *len, int *files) {
  inode *n = GetInode(index);
  if (n->type != DIR_TYPE || !require_dir_access(index, 04)) {
    *len = 0;
    return false;
  }

  constexpr int entry_size = sizeof(dirEntry);
  *len = n->length / entry_size;

  for (int i = 0; i < *len; ++i) {
    dirEntry entry;
    files[i] = raw_read_dir_entry(index, i, &entry) ? entry.file_id : -1;
  }

  return true;
}

// 创建一个新文件
bool CreateFile(const char *file_name) {
  int parent = -1;
  std::string name;
  if (!resolve_parent(file_name, &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  if (!require_dir_access(parent, 02 | 01)) {
    return false;
  }

  if (has_file(parent, name.c_str()) >= 0) {
    fprintf(stderr, "当前目录已经有%s\n", name.c_str());
    return false;
  }

  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  int index = NewFile(FILE_TYPE, name.c_str(), GetCurrentUser()->user_name);
  if (index <= 0) {
    return false;
  }
  dirEntry entry = make_entry(index, name.c_str());

  // 把新文件添加到当前目录
  Append(parent, sizeof(dirEntry), (const char *)&entry);
  return true;
}

// 获取当前目录下的指定文件的index，pos表示目录中的位置
int Open(const char *file_name, int *pos) {
  int fd = resolve_path(file_name, pos);
  if (fd < 0) {
    fprintf(stderr, "当前目录没有此文件\n");
    return -1;
  }
  return fd;
}

int OpenFile(const char *file_name, const char *mode) {
  int fd = Open(file_name);
  if (fd < 0) {
    return 0;
  }

  int open_mode = parse_open_mode(mode);
  if (open_mode == 0) {
    return 0;
  }

  if (IsOpen(fd)) {
    fprintf(stderr, "文件已打开。\n");
    return fd;
  }

  open_file.insert(fd);
  open_file_mode[fd] = open_mode;
  return fd;
}

bool CloseFile(const char *file_name) {
  int fd = Open(file_name);
  if (fd < 0) {
    fprintf(stderr, "不存在的文件。\n");
    return true;
  }

  if (IsOpen(fd) == false) {
    fprintf(stderr, "未打开的文件。\n");
    return true;
  }
  open_file.erase(fd);
  open_file_mode.erase(fd);
  return true;
}

// 删除一个文件。
bool DeleteFile(const char *file_name) {
  int pos = -1;
  int parent = -1;
  int fd = resolve_path(file_name, &pos, &parent);
  if (fd < 0 || pos < 0 || GetInode(fd)->type == DIR_TYPE) {
    fprintf(stderr, "不存在的文件。\n");
    return true;
  }

  if (!require_dir_access(parent, 02 | 01)) {
    return false;
  }

  if (ValidateCurrent(fd) == false) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (strcmp(GetInode(fd)->file_name, ".") == 0 || strcmp(GetInode(fd)->file_name, "..") == 0) {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  inode *n = GetInode(fd);
  inode *nn = nullptr;  // 如果文件为链接位置，则nn指向源文件。
  bool need_del = false;
  if (n->type == LINK_TYPE) {
    nn = GetInode(n->link_inode);
    int cnt = GetLinkCount(nn->id) - 1;
    SetLinkCount(nn->id, cnt);
    need_del = cnt == 0;
  } else {
    int cnt = GetLinkCount(n->id) - 1;
    SetLinkCount(n->id, cnt);
    need_del = cnt == 0;
  }

  dirEntry entry = empty_entry();
  WriteEntry(parent, pos, sizeof(dirEntry), (const char *)&entry);

  // 如果链接为0，则删除源文件。
  if (need_del) {
    RemoveFile(nn != nullptr ? nn->id : n->id);
    fprintf(stdout, "删除文件%s\n", file_name);
  } else {
    fprintf(stdout, "删除链接%s %d\n", file_name, n->id);
  }

  if (nn != nullptr) {
    RemoveFile(n->id);
    PutInode(nn->id, true);
  }

  PutInode(n->id, true);
  open_file.erase(nn != nullptr ? nn->id : n->id);
  open_file_mode.erase(nn != nullptr ? nn->id : n->id);
  return true;
}

// 递归检查文件夹是否有权限，如果文件夹下任意一个文件没有权限，则无法删除这个文件夹。
static bool validate_dir_index(int fd) {
  if (!require_dir_access(fd, 02 | 01)) {
    return false;
  }

  inode *d = GetInode(fd);
  if (d->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  const int num = d->length / sizeof(dirEntry);

  int i;
  for (i = 0; i < num; ++i) {
    dirEntry entry;
    if (!raw_read_dir_entry(fd, i, &entry)) {
      continue;
    }

    if (entry.file_id > 0 && GetInode(entry.file_id)->type != USER_TYPE) {
      inode *n = GetInode(entry.file_id);
      if (ValidateCurrent(n->id) == false) {
        break;
      } else if (n->type == DIR_TYPE && validate_dir_index(n->id) == false) {
        break;
      }
    }
  }

  return i == num;  // 所有文件都通过验证
}

static bool remove_dir_contents(int fd) {
  inode *d = GetInode(fd);
  const int num = d->length / sizeof(dirEntry);

  for (int i = 0; i < num; ++i) {
    dirEntry entry;
    if (!raw_read_dir_entry(fd, i, &entry)) {
      continue;
    }
    if (entry.file_id <= 0) {
      continue;
    }

    inode *n = GetInode(entry.file_id);
    if (n->type == DIR_TYPE) {
      remove_dir_contents(n->id);
      dirEntry empty = empty_entry();
      WriteEntry(fd, i, sizeof(dirEntry), (const char *)&empty);
      RemoveFile(n->id);
    } else {
      dirEntry empty = empty_entry();
      WriteEntry(fd, i, sizeof(dirEntry), (const char *)&empty);

      inode *src = n->type == LINK_TYPE ? GetInode(n->link_inode) : n;
      int cnt = GetLinkCount(src->id) - 1;
      SetLinkCount(src->id, cnt);
      if (cnt == 0) {
        RemoveFile(src->id);
      } else {
        PutInode(src->id, true);
      }

      if (n->type == LINK_TYPE) {
        RemoveFile(n->id);
      } else {
        PutInode(n->id, true);
      }
      open_file.erase(src->id);
      open_file.erase(n->id);
      open_file_mode.erase(src->id);
      open_file_mode.erase(n->id);
    }
  }

  return true;
}

bool DeleteDir(const char *dir_name) {
  int pos = -1;
  int parent = -1;
  int fd = resolve_path(dir_name, &pos, &parent);
  if (fd < 0 || pos < 0) {
    fprintf(stderr, "目录不存在\n");
    return true;
  }

  if (!require_dir_access(parent, 02 | 01)) {
    return false;
  }

  // 递归检查所有目录下所有文件。
  if (validate_dir_index(fd) == false) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (ValidateCurrent(fd) == false) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (strcmp(GetInode(fd)->file_name, ".") == 0 || strcmp(GetInode(fd)->file_name, "..") == 0) {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  inode *d = GetInode(fd);
  if (d->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  remove_dir_contents(fd);

  dirEntry entry = empty_entry();
  WriteEntry(parent, pos, sizeof(dirEntry), (const char *)&entry);
  PutInode(d->id, true);
  return RemoveFile(fd);  // 删除这个目录
}

bool CreateDir(const char *dir_name) {
  int parent = -1;
  std::string name;
  if (!resolve_parent(dir_name, &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  if (!require_dir_access(parent, 02 | 01)) {
    return false;
  }

  if (has_file(parent, name.c_str()) >= 0) {
    fprintf(stderr, "目录下已存在相同名字\n");
    return false;
  }

  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  int fd = NewFile(DIR_TYPE, name.c_str(), GetCurrentUser()->user_name);
  if (fd < 0) {
    return false;
  }

  // 创建文件夹。
  inode *n = GetInode(fd);
  n->last_dir = parent;

  dirEntry entry = make_entry(fd, name.c_str());
  Append(parent, sizeof(dirEntry), (const char *)&entry);
  PutInode(n->id, true);
  return true;
}

bool NextDir(const char *dir_name) {
  int fd = resolve_path(dir_name);
  if (fd < 0 || GetInode(fd)->type != DIR_TYPE) {
    fprintf(stderr, "无此目录\n");
    return false;
  }

  if (!require_dir_access(fd, 01)) {
    return false;
  }

  current_dir_index = fd;
  return true;
}

bool LastDir() {
  inode *n = GetInode(current_dir_index);

  if (n->last_dir <= 0) {
    fprintf(stderr, "已到根目录\n");
    return false;
  }
  if (!require_dir_access(current_dir_index, 01)) {
    return false;
  }
  current_dir_index = n->last_dir;
  return true;
}

// 打印出来目录下所有项。
void ShowDir() {
  if (!require_dir_access(current_dir_index, 04)) {
    return;
  }

  int len = 0;
  int *files = (int *)alloca(GetInode(current_dir_index)->length);
  ReadDir(current_dir_index, &len, files);

  for (int i = 0; i < len; ++i) {
    dirEntry entry;
    if (!raw_read_dir_entry(current_dir_index, i, &entry)) {
      continue;
    }

    if (entry.file_id > 0) {
      inode *n = GetInode(entry.file_id);
      inode *nn = nullptr;

      if (n->type == LINK_TYPE) {
        nn = GetInode(n->link_inode);
      }

      PRINT_FONT_YEL;
      fprintf(stdout, "[type]%s ", TYPE2NAME[n->type]);
      PRINT_FONT_GRE;
      fprintf(stdout, "[name]%s ", entry.file_name);
      PRINT_FONT_RED;
      fprintf(stdout, "[owner]%s [group]%s [size]%d [inode]%d [link]%d\n",
              GetOwnerName(n->id), GetGroupName(nn != nullptr ? nn->id : n->id),
              (nn != nullptr ? nn->length : n->length), n->id,
              (nn != nullptr ? GetLinkCount(nn->id) : GetLinkCount(n->id)));
      PRINT_FONT_BLA;
    }
  }

  fprintf(stdout, "\n");
}

bool ShowStat(const char *file_name) {
  int index = resolve_path(file_name);
  if (index < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  inode *n = GetInode(index);
  inode *target = n;
  if (n->type == LINK_TYPE) {
    target = GetInode(n->link_inode);
  }

  fprintf(stdout, "[type]%s [name]%s [inode]%d\n", TYPE2NAME[n->type], n->file_name, n->id);
  fprintf(stdout, "[owner]%s [group]%s [mode]%03o\n", GetOwnerName(target->id),
          GetGroupName(target->id), GetMode(target->id));
  fprintf(stdout, "[size]%d [link]%d\n", target->length, GetLinkCount(target->id));

  if (n->type == LINK_TYPE) {
    fprintf(stdout, "[target_inode]%d [target_name]%s [target_type]%s\n", target->id,
            target->file_name, TYPE2NAME[target->type]);
  }

  fprintf(stdout, "[direct]");
  bool printed = false;
  for (int i = 0; i < MAX_FIRST_INDEX; ++i) {
    if (target->first_index[i] > 0) {
      fprintf(stdout, "%s%d", printed ? "," : "", target->first_index[i]);
      printed = true;
    }
  }
  if (!printed) {
    fprintf(stdout, "0");
  }
  fprintf(stdout, "\n");

  if (target->type == FILE_TYPE) {
    fprintf(stdout, "[second]%d\n", target->second_index);
    if (target->second_index > 0) {
      indexBlock *block = GetIndexBlock(target->second_index);
      fprintf(stdout, "[second_data]");
      printed = false;
      for (int i = 0; i < MAX_SECOND_INDEX; ++i) {
        if (block->data_block[i] > 0) {
          fprintf(stdout, "%s%d", printed ? "," : "", block->data_block[i]);
          printed = true;
        }
      }
      if (!printed) {
        fprintf(stdout, "0");
      }
      fprintf(stdout, "\n");
    }
  } else {
    fprintf(stdout, "[second]N/A\n");
  }

  return true;
}

const char *NowDir() {
  init();
  inode *n = GetInode(current_dir_index);
  return GetInode(current_dir_index)->file_name;
}

// 获取当前路径
std::string GetPath() {
  init();

  int cur = current_dir_index;

  if (GetInode(cur)->last_dir <= 0 && cur != GetSuperBlock()->root_dir_id) {
    return "";
  }

  std::list<std::string> li;
  while (cur != GetSuperBlock()->root_dir_id) {
    inode *n = GetInode(cur);
    std::string s = n->file_name;
    li.push_front(s);
    cur = n->last_dir;
  }

  std::string s = (li.empty() ? "/" : "");
  for (auto &str : li) {
    s += "/" + str;
  }

  return s;
}

// 链接
bool Link(const char *src, const char *dst) {
  int i = resolve_path(src);
  if (i < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  int parent = -1;
  std::string name;
  if (!resolve_parent(dst, &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  if (!require_dir_access(parent, 02 | 01)) {
    return false;
  }

  int j = has_file(parent, name.c_str());
  if (j >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }
  inode *old = GetInode(i);
  // 链接的链接，只应该链接到源文件。
  while (old->type == LINK_TYPE) {
    i = old->link_inode;
    old = GetInode(i);
  }

  if (old->type != FILE_TYPE) {
    fprintf(stderr, "暂不支持该类型链接\n");
    return false;
  }

  int index = NewFile(LINK_TYPE, name.c_str(), GetCurrentUser()->user_name);
  if (index <= 0) {
    return false;
  }

  inode *n = GetInode(index);
  SetLinkCount(old->id, GetLinkCount(old->id) + 1);
  n->link_inode = i;

  dirEntry entry = make_entry(index, name.c_str());

  Append(parent, sizeof(dirEntry), (const char *)&entry);
  PutInode(n->id, true);
  PutInode(old->id, true);
  return true;
}

// 重命名
bool Rename(const char *old_name, const char *new_name) {
  int old_pos = -1;
  int old_parent = -1;
  int i = resolve_path(old_name, &old_pos, &old_parent);
  if (i < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  if (ValidateCurrent(i) == false) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (!require_dir_access(old_parent, 02 | 01)) {
    return false;
  }

  int new_parent = -1;
  std::string name;
  if (!resolve_parent(new_name, &new_parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  if (!require_dir_access(new_parent, 02 | 01)) {
    return false;
  }

  int j = has_file(new_parent, name.c_str());
  if (j >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }

  int len = name.size();

  if (len >= MAX_NAME_LENGTH) {
    fprintf(stderr, "文件名过长\n");
    return false;
  }
  inode *n = GetInode(i);
  memset(n->file_name, 0, MAX_NAME_LENGTH);

  // 修改文件名。
  memcpy(n->file_name, name.c_str(), len);
  if (old_parent != new_parent) {
    dirEntry entry = empty_entry();
    WriteEntry(old_parent, old_pos, sizeof(dirEntry), (const char *)&entry);
    entry = make_entry(i, name.c_str());
    Append(new_parent, sizeof(dirEntry), (const char *)&entry);
    if (n->type == DIR_TYPE) {
      n->last_dir = new_parent;
    }
  } else if (old_pos >= 0) {
    dirEntry entry = make_entry(i, name.c_str());
    WriteEntry(old_parent, old_pos, sizeof(dirEntry), (const char *)&entry);
  }
  PutInode(n->id, true);
  return true;
}

// 拷贝
bool Copy(const char *file, const char *dir) {
  int pos = -1;
  int src_parent = -1;
  int i = resolve_path(file, &pos, &src_parent);
  if (i < 0 || GetInode(i)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  int j = resolve_path(dir);
  if (j < 0 || GetInode(j)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }

  if (!require_dir_access(j, 02 | 01)) {
    return false;
  }

  // 如果目标文件夹已经有了同名文件，则不能拷贝。
  inode *f = GetInode(i);
  if (has_file(j, f->file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  // 把文件 i 拷贝到文件夹 j 中。
  int index = NewFile(f->type, f->file_name, GetCurrentUser()->user_name);
  if (index <= 0) {
    return false;
  }
  inode *n = GetInode(index);

  // 如果 f 被拷贝文件LINK，不需要则不需要把源文件也拷贝
  if (f->type == LINK_TYPE) {
    n->link_inode = f->link_inode;
    inode *nn = GetInode(n->link_inode);
    SetLinkCount(nn->id, GetLinkCount(nn->id) + 1);
    SetLinkCount(n->id, GetLinkCount(nn->id));
    SetMode(n->id, GetMode(nn->id));
    PutInode(nn->id, true);
  } else {
    // 把文件内容拷贝了。
    char *buf = (char *)alloca(f->length);
    Read(f->id, 0, f->length, buf);
    bool was_open = IsOpen(n->id);
    int old_mode = open_file_mode[n->id];
    open_file.insert(n->id);
    open_file_mode[n->id] = OPEN_WRITE;
    Write(n->id, 0, f->length, buf);
    if (!was_open) {
      open_file.erase(n->id);
      open_file_mode.erase(n->id);
    } else {
      open_file_mode[n->id] = old_mode;
    }
  }

  dirEntry entry = make_entry(index, f->file_name);
  Append(j, sizeof(entry), (const char *)&entry);
  PutInode(n->id, true);
  PutInode(f->id, true);
  return true;
}

// 移动
bool Move(const char *file, const char *dir) {
  int pos = -1;
  int src_parent = -1;
  int i = resolve_path(file, &pos, &src_parent);
  if (i < 0 || GetInode(i)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  if (ValidateCurrent(i) == false) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  if (!require_dir_access(src_parent, 02 | 01)) {
    return false;
  }

  int j = resolve_path(dir);
  if (j < 0 || GetInode(j)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }

  if (!require_dir_access(j, 02 | 01)) {
    return false;
  }

  inode *n = GetInode(i);
  if (has_file(j, n->file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  // 把文件 i 移动到文件夹 j 中。
  // 移动，只需要在原来的文件夹中删除index，在新文件夹中增加index即可。
  dirEntry entry = empty_entry();
  WriteEntry(src_parent, pos, sizeof(dirEntry), (const char *)&entry);
  entry = make_entry(i, n->file_name);
  Append(j, sizeof(entry), (const char *)&entry);
  return true;
}

bool Load(const char *src, const char *file) {
  // 检查
  int fd = open(src, O_RDONLY);
  if (fd < 0) {
    fprintf(stderr, "不存在文件%s\n", src);
    close(fd);
    return false;
  }

  int index = Open(file);
  if (index < 0 || GetInode(index)->type != FILE_TYPE) {
    fprintf(stderr, "不存在文件%s\n", file);
    close(fd);
    return false;
  }

  if (ValidateCurrent(index) == false) {
    fprintf(stderr, "无权限\n");
    close(fd);
    return false;
  }

  if (IsOpen(index) == false) {
    fprintf(stderr, "未打开\n");
    close(fd);
    return false;
  }

  // 先拷贝到buf，再append到文件
  struct stat s;
  fstat(fd, &s);
  int len = s.st_size;
  char *buf = (char *)alloca(len + 1);
  memset(buf, 0, len + 1);
  read(fd, buf, len);

  Append(index, len, buf);
  close(fd);
  return true;
}

void ReadFile(const char *file) {
  int fd = Open(file);
  if (fd < 0) {
    fprintf(stderr, "读取出错\n");
    return;
  }

  if (IsOpen(fd) == false) {
    fprintf(stderr, "未打开\n");
    return;
  }

  inode *n = GetInode(fd);
  if (n->type == LINK_TYPE) {
    n = GetInode(n->link_inode);
  }

  char *s = (char *)alloca(n->length + 1);
  memset(s, 0, n->length + 1);

  // 读取
  int len = Read(fd, 0, n->length, s);
  s[len] = '\0';

  // 按字节打印，避免因为'\0'出现问题。
  PRINT_FONT_GRE
  for (int i = 0; i < len; ++i) {
    putc(s[i], stdout);
  }
  PRINT_FONT_RED
  fprintf(stdout, "\n共读取%d字节\n", len);
  PRINT_FONT_BLA;
}
