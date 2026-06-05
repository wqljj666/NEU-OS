#ifndef FILE_STORE_H
#define FILE_STORE_H

#include "fs_types.h"

class FileStore {
 public:
  static FileStore &instance();

  int rawWrite(int index, int pos, int len, const char *buf);
  int rawRead(int index, int pos, int len, char *buf);
  int create(file_type type, const char *file_name, const char *owner_name);
  bool truncate(int index, int length);
  bool remove(int index);

 private:
  FileStore() = default;
};

#endif
