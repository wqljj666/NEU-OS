#include <string>
#include "access_control.h"
#include "filesystem.h"
#include "fs_types.h"
#include "session.h"

const char *TYPE2NAME[] = {"FILE", "DIRE", "USER"};

bool IsOpen(int inode_id) { return Session::instance().isOpen(inode_id); }

bool CanRead(int inode_id) { return Session::instance().canRead(inode_id); }

bool CanWrite(int inode_id) { return Session::instance().canWrite(inode_id); }

bool ValidateCurrent(int inode_id) { return AccessControl::instance().canManage(inode_id); }

bool Chmod(const char *file_name, int mode) {
  return FileSystem::instance().chmod(file_name, mode);
}

bool Chgrp(const char *file_name, const char *group) {
  return FileSystem::instance().chgrp(file_name, group);
}

bool ReadDir(int inode_id, int *length, int *files) {
  return FileSystem::instance().readDirectory(inode_id, length, files);
}

bool CreateFile(const char *file_name) { return FileSystem::instance().createFile(file_name); }

int Open(const char *file_name, int *entry_index) {
  return FileSystem::instance().inodeForPath(file_name, entry_index);
}

int OpenFile(const char *file_name, const char *mode) {
  return FileSystem::instance().openFile(file_name, mode);
}

bool CloseFile(const char *file_name) { return FileSystem::instance().closeFile(file_name); }

bool DeleteFile(const char *file_name) { return FileSystem::instance().deleteFile(file_name); }

bool DeleteDir(const char *dir_name) { return FileSystem::instance().deleteDirectory(dir_name); }

bool CreateDir(const char *dir_name) { return FileSystem::instance().createDirectory(dir_name); }

bool NextDir(const char *dir_name) { return FileSystem::instance().changeToDirectory(dir_name); }

bool LastDir() { return FileSystem::instance().changeToParentDirectory(); }

void ShowDir() { FileSystem::instance().listDirectory(); }

bool ShowStat(const char *file_name) { return FileSystem::instance().stat(file_name); }

const char *NowDir() {
  static std::string name;
  name = FileSystem::instance().currentDirectoryName();
  return name.c_str();
}

std::string GetPath() { return FileSystem::instance().currentPath(); }

bool Link(const char *src, const char *dst) { return FileSystem::instance().link(src, dst); }

bool Rename(const char *old_name, const char *new_name) {
  return FileSystem::instance().rename(old_name, new_name);
}

bool Copy(const char *file, const char *dir) { return FileSystem::instance().copy(file, dir); }

bool Move(const char *file, const char *dir) { return FileSystem::instance().move(file, dir); }

bool Load(const char *src, const char *file) { return FileSystem::instance().load(src, file); }

void ReadFile(const char *file) { FileSystem::instance().readFile(file); }
