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
constexpr int MAX_FIRST_INDEX = 10;
constexpr int MAX_SECOND_INDEX = BLOCK_SIZE / sizeof(int);
constexpr int MAX_FILE_SIZE = (MAX_FIRST_INDEX + MAX_SECOND_INDEX) * BLOCK_SIZE;
constexpr int DIR_ENTRY_NUMBER = MAX_FIRST_INDEX * BLOCK_SIZE / (MAX_NAME_LENGTH + sizeof(int));
constexpr char root_path[] = "./MyFileSystem";
constexpr int OPEN_READ = 1;
constexpr int OPEN_WRITE = 2;
constexpr int DEFAULT_FILE_MODE = 0600;
constexpr int DEFAULT_DIR_MODE = 0755;
constexpr int FS_MAGIC = 0x4E455546;
constexpr int FS_FORMAT_VERSION = 3;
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

  union {
    int second_index;
    int parent_inode;
  };

  char owner_name[MAX_NAME_LENGTH];
  char group_name[MAX_NAME_LENGTH];
  int first_index[MAX_FIRST_INDEX];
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
