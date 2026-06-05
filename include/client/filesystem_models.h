#ifndef CLIENT_FILESYSTEM_MODELS_H
#define CLIENT_FILESYSTEM_MODELS_H

#include <string>
#include <vector>

struct OperationResult {
  bool ok = false;
  std::string message;
};

struct DirectoryEntryInfo {
  std::string name;
  std::string type;
  std::string owner;
  std::string group;
  int mode = 0;
  int size = 0;
  int inode = -1;
  int link_count = 0;
};

struct FileInfo {
  std::string name;
  std::string type;
  std::string owner;
  std::string group;
  int mode = 0;
  int size = 0;
  int inode = -1;
  int link_count = 0;
  std::vector<int> direct_blocks;
  int single_index = 0;
  std::vector<int> single_data_blocks;
  int double_index = 0;
  std::vector<int> double_index_blocks;
  std::vector<int> double_data_blocks;
  int triple_index = 0;
  std::vector<int> triple_index_blocks;
  std::vector<int> triple_data_blocks;
};

struct VolumeUsageInfo {
  int total_blocks = 0;
  int used_blocks = 0;
  int free_blocks = 0;
  int block_size = 0;
  int total_inodes = 0;
  int used_inodes = 0;
  int free_inodes = 0;
  int max_file_size = 0;
};

struct UserInfo {
  std::string name;
  std::string parent;
};

struct GroupInfo {
  std::string name;
  std::string user;
};

struct OpenFileInfo {
  int inode = -1;
  int mode = 0;
};

#endif
