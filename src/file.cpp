#include <string.h>
#include <algorithm>
#include "block_mapper.h"
#include "file_store.h"
#include "inode_allocator.h"
#include "logging.h"
#include "virtual_disk.h"

FileStore &FileStore::instance() {
  static FileStore store;
  return store;
}

int GetLinkCount(int index) { return VirtualDisk::instance().inodeAt(index)->link_count; }

void SetLinkCount(int index, int count) { VirtualDisk::instance().inodeAt(index)->link_count = count; }

int GetMode(int index) { return VirtualDisk::instance().inodeAt(index)->mode; }

void SetMode(int index, int mode) { VirtualDisk::instance().inodeAt(index)->mode = mode & 0777; }

int FileStore::create(file_type type, const char *file_name, const char *owner_name) {
  const size_t file_name_len = strlen(file_name);
  const size_t owner_name_len = strlen(owner_name);
  if (file_name_len >= MAX_NAME_LENGTH || owner_name_len >= MAX_NAME_LENGTH) {
    fprintf(stderr, "文件名或所有者名过长\n");
    return -1;
  }

  int index = InodeAllocator::instance().allocate();
  if (index <= 0) {
    return index;
  }

  inode *n = VirtualDisk::instance().inodeAt(index);
  memset(n, 0, INODE_SIZE);
  n->type = type;
  n->link_count = 1;
  n->id = index;
  n->length = 0;
  n->second_index = 0;

  memcpy(n->owner_name, owner_name, owner_name_len);
  memcpy(n->group_name, owner_name, owner_name_len);
  n->mode = type == DIR_TYPE ? DEFAULT_DIR_MODE : DEFAULT_FILE_MODE;

  VirtualDisk::instance().flushInode(index);
  return index;
}

// 内部字节流写入。权限和打开状态由面向用户的入口检查。
int FileStore::rawWrite(int index, int pos, int len, const char *buf) {
  if (index <= 0 || pos < 0 || len <= 0 || buf == nullptr) {
    return 0;
  }

  inode *n = VirtualDisk::instance().inodeAt(index);

  if (pos >= MAX_FILE_SIZE) {
    return 0;
  }
  len = std::min(len, MAX_FILE_SIZE - pos);

  int start_i = pos / BLOCK_SIZE;              // 起始块的编号
  int end_i = (pos + len - 1) / BLOCK_SIZE;    // 结束块的编号
  int start_pos = pos % BLOCK_SIZE;            // 偏移量
  int w_size = 0;                              // 实际写入的字节数

  for (int i = start_i; i <= end_i && len > 0; ++i) {
    int b = -1;
    dataBlock *block = BlockMapper::instance().get(n, i, &b, true);

    if (block == nullptr || b <= 0 || b >= MAX_BLOCK_NUMBER) {
      break;
    }

    int s = std::min(BLOCK_SIZE - start_pos, len);
    memcpy(block->content + start_pos, buf + w_size, s);
    start_pos += s;
    start_pos %= BLOCK_SIZE;

    LOG("写入块%d\n", b);
    VirtualDisk::instance().flushBlock(b);
    len -= s;
    w_size += s;
  }

  n->length = std::max(pos + w_size, n->length);
  VirtualDisk::instance().flushInode(n->id);

  if (n->second_index > 0) {
    VirtualDisk::instance().flushBlock(n->second_index);
  }

  LOG("共写入%d字节\n", w_size);
  return w_size;
}

// 内部字节流读取。稀疏文件中未分配的块按全零读取。
int FileStore::rawRead(int index, int pos, int len, char *buf) {
  if (index <= 0 || pos < 0 || len <= 0 || buf == nullptr) {
    return 0;
  }

  inode *n = VirtualDisk::instance().inodeAt(index);

  if (pos >= n->length || pos >= MAX_FILE_SIZE) {
    return 0;
  }

  len = std::min(len, std::min(n->length - pos, MAX_FILE_SIZE - pos));

  int start_i = pos / BLOCK_SIZE;
  int end_i = (pos + len - 1) / BLOCK_SIZE;
  int start_pos = pos % BLOCK_SIZE;
  int r_size = 0;

  for (int i = start_i; i <= end_i && len > 0; ++i) {
    int b = -1;
    dataBlock *block = BlockMapper::instance().get(n, i, &b, false);
    int s = std::min(BLOCK_SIZE - start_pos, len);

    if (block == nullptr || b <= 0 || b >= MAX_BLOCK_NUMBER) {
      memset(buf + r_size, 0, s);
    } else {
      memcpy(buf + r_size, block->content + start_pos, s);
      LOG("读取块%d\n", b);
    }

    start_pos = 0;
    len -= s;
    r_size += s;
  }

  LOG("共读取%d字节\n", r_size);
  return r_size;
}

bool FileStore::truncate(int index, int length) {
  if (index <= 0 || length < 0) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(index);
  if (length > n->length) {
    return false;
  }

  int first_free_block = (length + BLOCK_SIZE - 1) / BLOCK_SIZE;
  if (length > 0 && length % BLOCK_SIZE != 0) {
    int block_id = 0;
    dataBlock *block = BlockMapper::instance().get(n, length / BLOCK_SIZE, &block_id, false);
    if (block != nullptr && block_id > 0) {
      memset(block->content + length % BLOCK_SIZE, 0, BLOCK_SIZE - length % BLOCK_SIZE);
      VirtualDisk::instance().flushBlock(block_id);
    }
  }

  BlockMapper::instance().releaseFrom(n, first_free_block);

  n->length = length;
  VirtualDisk::instance().flushInode(index);
  return true;
}

// 删除一个文件，释放block块。
bool FileStore::remove(int index) {
  inode *n = VirtualDisk::instance().inodeAt(index);

  BlockMapper::instance().releaseAll(n);

  memset(n, 0, INODE_SIZE);
  VirtualDisk::instance().flushInode(index);
  InodeAllocator::instance().release(index);
  return true;
}

int NewFile(file_type type, const char *file_name, const char *owner_name) {
  return FileStore::instance().create(type, file_name, owner_name);
}

int RawWrite(int index, int pos, int len, const char *buf) {
  return FileStore::instance().rawWrite(index, pos, len, buf);
}

int RawRead(int index, int pos, int len, char *buf) {
  return FileStore::instance().rawRead(index, pos, len, buf);
}

bool RemoveFile(int index) { return FileStore::instance().remove(index); }
