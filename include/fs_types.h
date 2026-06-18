#ifndef FS_TYPES_H
#define FS_TYPES_H

// 【项目定位】本项目是 UNIX-like 多用户、多级目录文件系统模拟器。
// 宿主机上的普通文件 MyFileSystem 被当作虚拟磁盘使用；虚拟磁盘内部主要分为：
// 1. superBlock：文件系统总账本；
// 2. inode 区：保存文件、目录、用户表、组表等对象的元数据；
// 3. dataBlock 区：保存普通文件内容、目录项数组、索引块或空闲块组。
//
// 注意：这里定义的是本项目的磁盘格式，结构体会直接落到 MyFileSystem 中，
// 所以字段大小和排列不能随意改变。

// 示例：
// 文件名 a.txt
//     ↓ 目录项 dirEntry
// inode 号
//     ↓ inode 表
// 文件属性 + 数据块地址
//     ↓ 数据块区
// 真实文件内容
//
// “目录项负责名字，inode 负责属性和地址，数据块负责内容。”
constexpr int MAX_NAME_LENGTH = 32;
constexpr int MAX_PASSWD_LENGTH = 32;
constexpr int INODE_SIZE = 128;
constexpr int BLOCK_SIZE = 4096;
constexpr int DISK_SIZE = 50 * 1024 * 1024 + BLOCK_SIZE;
constexpr int MEM_SIZE = DISK_SIZE;

constexpr int MAX_BLOCK_NUMBER = (DISK_SIZE - BLOCK_SIZE) / (INODE_SIZE + BLOCK_SIZE);
constexpr int MAX_INODE_NUMBER = MAX_BLOCK_NUMBER;
constexpr int INODE_OFFSET = BLOCK_SIZE;
constexpr int DATA_BLOCK_OFFSET = MAX_BLOCK_NUMBER * INODE_SIZE + INODE_OFFSET;


// 0.inode.address 是类 UNIX 的混合索引表：
// address[0..6] 直接指向数据块；address[7] 指向一级间接索引块；
// address[8] 指向二级间接索引块；address[9] 指向三级间接索引块。
constexpr int INODE_ADDRESS_COUNT = 10;
constexpr int DIRECT_INDEX_COUNT = 7;
constexpr int SINGLE_INDEX_SLOT = 7;
constexpr int DOUBLE_INDEX_SLOT = 8;
constexpr int TRIPLE_INDEX_SLOT = 9;
constexpr int INDEX_BLOCK_POINTERS = BLOCK_SIZE / sizeof(int);
constexpr int SINGLE_INDIRECT_BLOCKS = INDEX_BLOCK_POINTERS;
constexpr int DOUBLE_INDIRECT_BLOCKS = INDEX_BLOCK_POINTERS * INDEX_BLOCK_POINTERS;
constexpr int MAX_FILE_RESERVED_BLOCKS = 3;

constexpr int ceilDiv(int value, int divisor) { return (value + divisor - 1) / divisor; }

// 计算某个文件如果占用 data_blocks 个数据块，需要额外多少索引块。
// 这里用于静态推导 MAX_FILE_SIZE，避免最大文件估算时忽略间接索引块本身。
constexpr int indexOverheadForFileBlocks(int data_blocks) {
  if (data_blocks <= DIRECT_INDEX_COUNT) {
    return 0;
  }

  int remaining = data_blocks - DIRECT_INDEX_COUNT;
  int overhead = 1;
  if (remaining <= SINGLE_INDIRECT_BLOCKS) {
    return overhead;
  }

  remaining -= SINGLE_INDIRECT_BLOCKS;
  overhead += 1 + ceilDiv(remaining, INDEX_BLOCK_POINTERS);
  if (remaining <= DOUBLE_INDIRECT_BLOCKS) {
    return overhead;
  }

  remaining -= DOUBLE_INDIRECT_BLOCKS;
  overhead += 1 + ceilDiv(remaining, INDEX_BLOCK_POINTERS * INDEX_BLOCK_POINTERS) +
              ceilDiv(remaining, INDEX_BLOCK_POINTERS);
  return overhead;
}

constexpr int computeMaxFileBlocks() {
  int best = 0;
  for (int blocks = 0; blocks < MAX_BLOCK_NUMBER; ++blocks) {
    if (blocks + indexOverheadForFileBlocks(blocks) <=
        MAX_BLOCK_NUMBER - 1 - MAX_FILE_RESERVED_BLOCKS) {
      best = blocks;
    }
  }
  return best;
}

constexpr int MAX_FILE_BLOCKS = computeMaxFileBlocks();
constexpr int MAX_FILE_SIZE = MAX_FILE_BLOCKS * BLOCK_SIZE;
constexpr int DIR_ENTRY_NUMBER = DIRECT_INDEX_COUNT * BLOCK_SIZE / (MAX_NAME_LENGTH + sizeof(int));
constexpr char root_path[] = "./MyFileSystem";
constexpr int OPEN_READ = 1;
constexpr int OPEN_WRITE = 2;
constexpr int DEFAULT_FILE_MODE = 0600;
constexpr int DEFAULT_DIR_MODE = 0755;
constexpr int FS_MAGIC = 0x4E455546;
constexpr int FS_FORMAT_VERSION = 4;
constexpr int SUPER_FIXED_INT_COUNT = 10;
constexpr int INODE_BITMAP_SIZE = (MAX_INODE_NUMBER + 7) / 8;
constexpr int DATA_BLOCK_STACK_CAPACITY =
    (BLOCK_SIZE - SUPER_FIXED_INT_COUNT * sizeof(int) - INODE_BITMAP_SIZE) / sizeof(int);
constexpr int FREE_BLOCK_PADDING_SIZE =
    BLOCK_SIZE - sizeof(int) - DATA_BLOCK_STACK_CAPACITY * sizeof(int);

enum file_type : int {
  FILE_TYPE = 0,
  DIR_TYPE,
  USER_TYPE,
};

// 1.inode 是 UNIX-like 文件系统的核心。
// 目录项只负责保存“文件名 -> inode号”，而 inode 保存文件的属性和数据块地址。
// 因此查找文件时先通过目录项找到 inode，再通过 inode 找到真正的数据块。
// 本项目没有使用 FAT 表链式分配，而是通过 inode.address[] 和多级索引块定位文件数据。
struct inode {
  file_type type;
  int id;
  // length 是文件当前逻辑长度。它由 write/load/truncate 改变，不等于已分配块数；
  // 稀疏写可能让 length 很大，但中间未写过的逻辑块不一定分配物理块。
  int length;
  int link_count;
  int mode;

  int parent_inode;
  char owner_name[MAX_NAME_LENGTH];
  char group_name[MAX_NAME_LENGTH];

  //1.5.inode 里的 address[] 用来记录文件内容在哪里。
  //这个项目使用 UNIX-like 的混合索引结构。
  //前面的地址项可以直接指向数据块，后面的地址项可以指向一级、二级、三级间接索引块。
  //这样小文件访问很快，大文件也可以通过间接索引扩展。
  int address[INODE_ADDRESS_COUNT];
};
static_assert(sizeof(inode) == INODE_SIZE);
static_assert(BLOCK_SIZE % INODE_SIZE == 0);

struct dataBlock {
  char content[BLOCK_SIZE];
};
static_assert(sizeof(dataBlock) == BLOCK_SIZE);

// 间接索引块和普通数据块一样占 4096 字节，但内容解释为 int 数组。
// BlockMapper 会按 level=1/2/3 将这些编号递归解释为数据块或下级索引块。
struct indexBlock {
  int data_block[BLOCK_SIZE / sizeof(int)];
};
static_assert(sizeof(indexBlock) == BLOCK_SIZE);
static_assert(sizeof(indexBlock) == sizeof(dataBlock));

// 2.superBlock 位于虚拟卷第 0 块，是整个文件系统的“总账本”。
// 它记录文件卷版本、根目录 inode、用户表 inode、用户组表 inode、
// inode 位图和当前一组空闲块栈。打开旧格式文件时依赖 magic/version 做兼容检查。
struct superBlock {
  int magic;
  int version;
  int block_size;
  int inode_size;
  int max_block_number;
  int max_inode_number;
  int root_dir_id;
  int user_info_id;
  int group_info_id;
  int stack_num;
  unsigned char inode_bitmap[INODE_BITMAP_SIZE];
  int stack[DATA_BLOCK_STACK_CAPACITY];
};
static_assert(sizeof(superBlock) == BLOCK_SIZE);

// 3.数据块采用成组链接法：
// 当 superBlock.stack 装满时，把一组空闲块编号写入某个空闲数据块本身，形成“空闲块组”的链式扩展。
struct freeBlock {
  int stack_num;
  int stack[DATA_BLOCK_STACK_CAPACITY];
  unsigned char padding[FREE_BLOCK_PADDING_SIZE];
};
static_assert(sizeof(freeBlock) == BLOCK_SIZE);

//4总.dirEntry 是目录项。建立“文件名到 inode 号”的映射。
// 目录文件的内容就是 dirEntry 数组。每个目录项只做 name -> inode 映射，
// 这也是硬链接能够让多个名字指向同一 inode 的原因。
struct dirEntry {
  char file_name[MAX_NAME_LENGTH];
  int file_id;
};

// 用户表和用户组表也以 USER_TYPE 文件存储在虚拟卷中，因此用户/组可持久化。
struct userEntry {
  char user_name[MAX_NAME_LENGTH];
  char user_passwd[MAX_PASSWD_LENGTH];
  char parent[MAX_NAME_LENGTH];
};

struct groupEntry {
  char group_name[MAX_NAME_LENGTH];
  char user_name[MAX_NAME_LENGTH];
};

#endif
