#ifndef FILE_SERVICE_H
#define FILE_SERVICE_H

class FileService {
 public:
  static FileService &instance();

  int write(int index, int pos, int len, const char *buf);
  int append(int index, int len, const char *buf);
  int read(int index, int pos, int len, char *buf);
  int readEntry(int index, int position, int size, char *buf);
  int writeEntry(int index, int position, int size, const char *buf);

 private:
  FileService() = default;
};

#endif
