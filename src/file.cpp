#include <string.h>
#include <algorithm>
#include "block_mapper.h"
#include "file_store.h"
#include "inode_allocator.h"
#include "logging.h"
#include "virtual_disk.h"

// 【模块定位】FileStore 是最底层的 inode 字节流操作模块。
// 它不关心用户命令、路径字符串、权限和打开模式，只根据 inode 编号、
// 字节偏移和长度读写文件内容。真正的权限检查在 FileService/FileSystem 层。

// read/write 的核心流程：
// inode -> 文件内偏移 -> 逻辑块号 -> BlockMapper -> 物理块号 -> dataBlock 内容。


// 【答辩可讲】FileStore 不判断直接块/一级间接/二级间接，统一交给 BlockMapper。
//整个进程中只维护一个 FileStore 实例
// 所有模块通过 FileStore::instance() 使用它
FileStore &FileStore::instance() {
  static FileStore store;
  return store;
}

// FileStore 是“无权限检查”的底层存储层，只负责 inode 和字节流。
// 面向用户的读写权限、打开模式检查放在 FileService/FileSystem 层。
// 这种拆分便于验收说明分层：FileService 负责“能不能读写”，FileStore 负责“怎么落到块上”。

int GetLinkCount(int index) { return VirtualDisk::instance().inodeAt(index)->link_count; }

void SetLinkCount(int index, int count) { VirtualDisk::instance().inodeAt(index)->link_count = count; }

int GetMode(int index) { return VirtualDisk::instance().inodeAt(index)->mode; }

void SetMode(int index, int mode) { VirtualDisk::instance().inodeAt(index)->mode = mode & 0777; }


//1 【】FileStore::create()：
//只负责创建 inode，不负责把名字挂到目录里
int FileStore::create(file_type type, const char *file_name, const char *owner_name) {
  // 【验收讲解】创建文件对象时，FileStore 只创建 inode 本体。
  // 文件名并不保存在 inode 中，而是由调用方稍后写入父目录的 dirEntry。
  // 因此一个 inode 可以被多个目录项引用，这正是硬链接 link_count 的来源。

  //1 检查名字和所有者长度：
  //文件名长度不能超过 MAX_NAME_LENGTH、所有者名长度不能超过 MAX_NAME_LENGTH
  const size_t file_name_len = strlen(file_name);
  const size_t owner_name_len = strlen(owner_name);
  if (file_name_len >= MAX_NAME_LENGTH || owner_name_len >= MAX_NAME_LENGTH) {
    fprintf(stderr, "文件名或所有者名过长\n");
    return -1;
  }

  //2 分配 inode
  //无论是新文件/目录/系统表，第一步都是分配 inode；目录项稍后由 DirectoryStore 插入。
  int index = InodeAllocator::instance().allocate();
  if (index <= 0) {
    return index;
  }

  //3 找到 inode 并清零：可以避免旧数据残留，例如旧的地址数组、旧权限、旧文件长度。
  inode *n = VirtualDisk::instance().inodeAt(index);
  memset(n, 0, INODE_SIZE);

  //4 初始化 inode 元信息
  n->type = type;
  n->link_count = 1;
  n->id = index;
  n->length = 0;
  n->parent_inode = -1;

  //5 设置所有者、所属组和默认权限
  memcpy(n->owner_name, owner_name, owner_name_len);
  memcpy(n->group_name, owner_name, owner_name_len);
  // 文件默认 0600，目录默认 0755，接近 UNIX 的私有文件/可穿越目录语义。
  n->mode = type == DIR_TYPE ? DEFAULT_DIR_MODE : DEFAULT_FILE_MODE;

  //6 刷新 inode 并返回编号（flush）
  VirtualDisk::instance().flushInode(index);
  return index;
}

// 【】rawWrite 是真正写入文件内容的底层函数。
// 1. 根据 pos/len 计算会覆盖哪些文件逻辑块；
// 2. 对每个逻辑块调用 BlockMapper::get(..., allocate=true)；
// 3. 如果逻辑块尚未分配，BlockMapper 会申请数据块和必要的索引块；
// 4. 写入完成后更新 inode.length 并刷回 inode。
// 权限和打开状态由面向用户的入口检查，这里只关心 inode 和字节流。
int FileStore::rawWrite(int index, int pos, int len, const char *buf) {
  
  //1 参数合法性检查
  if (index <= 0 || pos < 0 || len <= 0 || buf == nullptr) {
    return 0;
  }

  //2 通过 inode 号找到 inode
  //交付inodeat
  inode *n = VirtualDisk::instance().inodeAt(index);

  //3 限制最大文件大小
  //如果起始位置已经超过最大文件大小，不允许写；如果写入长度会超过最大文件大小，就截断 len
  if (pos >= MAX_FILE_SIZE) {
    return 0;
  }
  len = std::min(len, MAX_FILE_SIZE - pos);

  //4 把字节偏移转换成逻辑块号
  // 把用户给出的字节偏移转换成文件逻辑块号和块内偏移。
  // BLOCK_SIZE = 4096；例如 pos=5000 时，逻辑块号是 1，块内偏移是 904。
  //底层是按块存储的。这里把文件内字节偏移转换成逻辑块号和块内偏移。
  int start_i = pos / BLOCK_SIZE;              // 起始逻辑块号
  int end_i = (pos + len - 1) / BLOCK_SIZE;    // 结束逻辑块号
  int start_pos = pos % BLOCK_SIZE;            // 起始块内偏移
  int w_size = 0;                              // 实际写入的字节数

  //5 循环处理每一个逻辑块：如果写入跨多个块，就循环处理。
  for (int i = start_i; i <= end_i && len > 0; ++i) {
    //6 用 BlockMapper 找物理块
    int b = -1;
    // 文件 inode + 逻辑块号 i
    // ↓
    // BlockMapper
    // ↓
    // 找到或分配物理数据块
    // ↓
    // 返回 dataBlock 指针和物理块号 b
    dataBlock *block = BlockMapper::instance().get(n, i, &b, true); 
    //参数	含义
    // n	当前文件的 inode
    // i	文件内逻辑块号
    // &b	输出物理块号
    // true	如果块不存在，允许分配

    //7 判断物理块是否有效
    if (block == nullptr || b <= 0 || b >= MAX_BLOCK_NUMBER) {
      break;
    }//如果映射或分配物理块失败，rawWrite 会停止写入，最后返回实际写入的字节数。
     //上层可以通过返回值判断是否完整写入。

    //8 计算当前块能写多少字节
    int s = std::min(BLOCK_SIZE - start_pos, len);

    //9 把数据复制到数据块
    // 只写当前物理块中本次覆盖的范围；跨块写入由循环继续处理下一个逻辑块。
    memcpy(block->content + start_pos, buf + w_size, s);

    //10 更新块内偏移
    start_pos += s;
    start_pos %= BLOCK_SIZE;

    //11 刷新数据块并更新计数
    LOG("写入块%d\n", b);
    VirtualDisk::instance().flushBlock(b);
    len -= s;
    w_size += s;
  }

  //12 更新 inode.length
  //pos + w_size 表示写入结束后的文件位置。写入越过原文件末尾时扩展文件长度；中间未分配的块保持“稀疏”。
  n->length = std::max(pos + w_size, n->length);
  VirtualDisk::instance().flushInode(n->id);

  //13 返回实际写入字节数
  //上层会用这个返回值判断是否写完整。
  LOG("共写入%d字节\n", w_size);
  return w_size;
}

//rawRead()：底层字节读取
// 【验收讲解】rawRead 是真正读取文件内容的底层函数。
// 它同样先把字节偏移换算成逻辑块号，再通过 BlockMapper 找物理块。
// 读取时 allocate=false，表示未分配的逻辑块不会因为读取而占用磁盘空间。
// 稀疏文件中未分配的块按全零读取。
int FileStore::rawRead(int index, int pos, int len, char *buf) {
    // | 参数      | 含义           |
    // | ------- | ------------ |
    // | `index` | 文件 inode 号   |
    // | `pos`   | 从文件第几个字节开始读  |
    // | `len`   | 最多读取多少字节     |
    // | `buf`   | 读出的内容写入这个缓冲区 |

  //1 参数检查
  if (index <= 0 || pos < 0 || len <= 0 || buf == nullptr) {
    return 0;
  }

  //2 根据inode号找到 inode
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
    // 读取时 allocate=false：读一个未写过的逻辑块不会让文件额外占用磁盘块。
    dataBlock *block = BlockMapper::instance().get(n, i, &b, false);
    int s = std::min(BLOCK_SIZE - start_pos, len);

    if (block == nullptr || b <= 0 || b >= MAX_BLOCK_NUMBER) {
      // 稀疏文件未分配的逻辑块不报错，按全 0 返回，这是常见文件系统语义。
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
  // truncate 用于缩短文件：新长度之后的逻辑块都要释放。
  // 这会触发 BlockMapper::releaseFrom 回收直接块、间接索引块和数据块，避免空间泄漏。
  if (index <= 0 || length < 0) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(index);
  if (length > n->length) {
    return false;
  }

  // first_free_block 之后的逻辑块全部释放；如果截断在块中间，
  // 先把剩余字节清零，避免之后读取到旧内容。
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

  // 截断后 inode.length 是新的逻辑长度；被释放的块会回到空闲块管理结构。
  n->length = length;
  VirtualDisk::instance().flushInode(index);
  return true;
}

// 删除最后一个链接对应的 inode：释放所有直接/间接数据块，再释放 inode 号。
// 如果还有其它硬链接，FileSystem::deleteFile 只会减少 link_count，不会调用这里。
bool FileStore::remove(int index) {
  inode *n = VirtualDisk::instance().inodeAt(index);

  // releaseAll 会释放 inode.address[] 指向的直接块、各级间接索引块以及数据块。
  // FileStore::remove 只应在 link_count 归零时调用。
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
