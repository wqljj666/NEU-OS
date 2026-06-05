#include <stdio.h>
#include "access_control.h"
#include "file_service.h"
#include "file_store.h"
#include "fs_types.h"
#include "session.h"
#include "virtual_disk.h"

FileService &FileService::instance() {
  static FileService service;
  return service;
}

int FileService::write(int index, int pos, int len, const char *buf) {
  if (index <= 0) {
    return 0;
  }

  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type != USER_TYPE && !AccessControl::instance().canWrite(index)) {
    fprintf(stderr, "无权限\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().canWrite(index)) {
    fprintf(stderr, "文件未以写模式打开\n");
    return 0;
  }

  if (pos < 0 || len <= 0) {
    fprintf(stderr, "写入小于等于0，无效写入\n");
    return 0;
  }

  if (pos >= MAX_FILE_SIZE || len > MAX_FILE_SIZE - pos) {
    fprintf(stderr, "文件过大，将被截断\n");
  }

  return FileStore::instance().rawWrite(index, pos, len, buf);
}

int FileService::append(int index, int len, const char *buf) {
  if (index <= 0) {
    return 0;
  }

  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().canWrite(index)) {
    fprintf(stderr, "文件未以写模式打开\n");
    return 0;
  }

  return write(index, node->length, len, buf);
}

int FileService::read(int index, int pos, int len, char *buf) {
  if (index <= 0) {
    return 0;
  }

  inode *node = VirtualDisk::instance().inodeAt(index);
  if (node->type != USER_TYPE && !AccessControl::instance().canRead(index)) {
    fprintf(stderr, "无权限\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().isOpen(index)) {
    fprintf(stderr, "未打开文件\n");
    return 0;
  }

  if (node->type == FILE_TYPE && !Session::instance().canRead(index)) {
    fprintf(stderr, "文件未以读模式打开\n");
    return 0;
  }

  if (pos < 0 || len <= 0) {
    fprintf(stderr, "读取小于等于0，无效读取\n");
    return 0;
  }

  if (pos >= MAX_FILE_SIZE || len > MAX_FILE_SIZE - pos) {
    fprintf(stderr, "文件过大，读取将被截断\n");
  }

  return FileStore::instance().rawRead(index, pos, len, buf);
}

int FileService::readEntry(int index, int position, int size, char *buf) {
  return read(index, position * size, size, buf);
}

int FileService::writeEntry(int index, int position, int size, const char *buf) {
  return write(index, position * size, size, buf);
}

int Write(int index, int pos, int len, const char *buf) {
  return FileService::instance().write(index, pos, len, buf);
}

int Append(int index, int len, const char *buf) {
  return FileService::instance().append(index, len, buf);
}

int Read(int index, int pos, int len, char *buf) {
  return FileService::instance().read(index, pos, len, buf);
}

int ReadEntry(int index, int position, int size, char *buf) {
  return FileService::instance().readEntry(index, position, size, buf);
}

int WriteEntry(int index, int position, int size, const char *buf) {
  return FileService::instance().writeEntry(index, position, size, buf);
}

bool CanReadFile(int index) { return AccessControl::instance().canRead(index); }

bool CanWriteFile(int index) { return AccessControl::instance().canWrite(index); }

bool CanExecuteFile(int index) { return AccessControl::instance().canExecute(index); }
