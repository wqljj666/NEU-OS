#ifndef FS_TYPES_H
#define FS_TYPES_H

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

struct inode {
  file_type type;
  int id;
  int length;
  int link_count;
  int mode;

  int parent_inode;
  char owner_name[MAX_NAME_LENGTH];
  char group_name[MAX_NAME_LENGTH];
  int address[INODE_ADDRESS_COUNT];
};
static_assert(sizeof(inode) == INODE_SIZE);
static_assert(BLOCK_SIZE % INODE_SIZE == 0);

struct dataBlock {
  char content[BLOCK_SIZE];
};
static_assert(sizeof(dataBlock) == BLOCK_SIZE);

struct indexBlock {
  int data_block[BLOCK_SIZE / sizeof(int)];
};
static_assert(sizeof(indexBlock) == BLOCK_SIZE);
static_assert(sizeof(indexBlock) == sizeof(dataBlock));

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

struct freeBlock {
  int stack_num;
  int stack[DATA_BLOCK_STACK_CAPACITY];
  unsigned char padding[FREE_BLOCK_PADDING_SIZE];
};
static_assert(sizeof(freeBlock) == BLOCK_SIZE);

struct dirEntry {
  char file_name[MAX_NAME_LENGTH];
  int file_id;
};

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
