#include <stdio.h>
#include <string>
#include "block_allocator.h"
#include "file_store.h"
#include "inode_allocator.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"


// 1.VolumeManager 负责文件卷级别的操作，比如 format 和 mount。
VolumeManager &VolumeManager::instance() {
  static VolumeManager manager;
  return manager;
}

void VolumeManager::initializeSuperBlock() {
  superBlock *super = VirtualDisk::instance().superBlockAt();

  // magic/version 是文件卷格式的“身份证”。打开已有 MyFileSystem 时会校验，
  // 防止旧结构或损坏文件被误当成当前版本使用。
  super->magic = FS_MAGIC;
  super->version = FS_FORMAT_VERSION;
  super->block_size = BLOCK_SIZE;
  super->inode_size = INODE_SIZE;
  super->max_block_number = MAX_BLOCK_NUMBER;
  super->max_inode_number = MAX_INODE_NUMBER;
  InodeAllocator::instance().initialize();
  BlockAllocator::instance().initialize();
}

void VolumeManager::initializeSystemFiles() {
  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  FileStore &files = FileStore::instance();

  // 根目录、用户表、用户组表都是真实 inode。用户和组因此能随文件卷持久化，
  // 但在 dir/tree 中会隐藏 USER_TYPE 元数据文件，避免影响用户视图。
  super->root_dir_id = files.create(DIR_TYPE, "/", "root");
  super->user_info_id = files.create(USER_TYPE, "user_info", "root");
  super->group_info_id = files.create(USER_TYPE, "group_info", "root");

  inode *root = disk.inodeAt(super->root_dir_id);
  root->parent_inode = -1;
  root->link_count = 1;
  root->mode = DEFAULT_DIR_MODE;
  disk.flushInode(root->id);

  inode *users = disk.inodeAt(super->user_info_id);
  users->parent_inode = -1;
  users->link_count = 1;
  users->mode = DEFAULT_FILE_MODE;
  disk.flushInode(users->id);

  inode *groups = disk.inodeAt(super->group_info_id);
  groups->parent_inode = -1;
  groups->link_count = 1;
  groups->mode = DEFAULT_FILE_MODE;
  disk.flushInode(groups->id);

  disk.flushSuperBlock();
}

void VolumeManager::initializeDefaultUsers() {
  superBlock *super = VirtualDisk::instance().superBlockAt();
  Session::instance().reset(super->root_dir_id, super->user_info_id);

  // 默认账号用于验收快速登录：root/root 以及 usr1/usr1 ... usr8/usr8。
  UserManager &users = UserManager::instance();
  users.addUser("root", "root", "root");
  users.addGroup("root");
  users.addUserToGroup("root", "root");
  for (int i = 1; i <= 8; ++i) {
    std::string user = "usr" + std::to_string(i);
    users.addUser(user, user, "root");
  }
}

bool VolumeManager::format(const char *file_name) {
  VirtualDisk &disk = VirtualDisk::instance();
  if (!disk.create(file_name)) {
    return false;
  }

  // 2.format 对应文件系统格式化。
  // 它不是简单清空文件，而是重新建立一个空的虚拟文件卷：
  // 1. 初始化超级块，记录文件卷的全局管理信息；
  // 2. 初始化 inode 位图，标记哪些 inode 可用；
  // 3. 初始化数据块空闲结构，为后续写文件分配空间；
  // 4. 创建根目录 inode；
  // 5. 创建用户表和用户组表等系统文件；
  // 6. 写入默认用户，使系统具备 login 能力。
  // 普通用户执行 format 会在 CommandShell 层被拒绝。
  initializeSuperBlock();
  initializeSystemFiles();
  initializeDefaultUsers();
  disk.flushAll();
  disk.unlockCommand();
  return true;
}

bool VolumeManager::isCompatible() const {
  const superBlock *super = VirtualDisk::instance().superBlockAt();
  return super->magic == FS_MAGIC && super->version == FS_FORMAT_VERSION &&
         super->block_size == BLOCK_SIZE && super->inode_size == INODE_SIZE &&
         super->max_block_number == MAX_BLOCK_NUMBER && super->max_inode_number == MAX_INODE_NUMBER;
}

bool VolumeManager::open(const char *file_name) {
  VirtualDisk &disk = VirtualDisk::instance();
  // open/mount 对应用户启动时选择 N：打开已有 MyFileSystem，
  // 将宿主机文件中的 superBlock、inode 区和 dataBlock 区重新映射到内存。
  MountResult result = disk.mount(file_name);
  if (result == MountResult::NeedsFormat) {
    return format(file_name);
  }
  if (result == MountResult::Error) {
    return false;
  }

  if (!isCompatible()) {
    fprintf(stderr, "文件系统格式不兼容，将重新格式化。\n");
    disk.close();
    return format(file_name);
  }

  // 挂载成功后，Session 当前目录恢复到根目录；用户仍需重新 login，
  // 但磁盘中的目录、文件、用户表、组表都从 MyFileSystem 中恢复。
  superBlock *super = disk.superBlockAt();
  Session::instance().reset(super->root_dir_id, super->user_info_id);
  return true;
}

bool VolumeManager::close() { return VirtualDisk::instance().close(); }

void VolumeManager::showUsage() const {
  // df/free 直接从分配器统计，而不是记录缓存值；这样能反映删除、截断、
  // 间接索引块回收后的真实状态。
  // blocks.used 包含普通文件数据块、目录数据块、间接索引块以及系统文件数据块；
  // inodes.used 则来自 inode_bitmap，能体现 create/delete/link_count 归零后的编号回收。
  int total_blocks = MAX_BLOCK_NUMBER - 1;
  int free_blocks = BlockAllocator::instance().countFree();
  int used_blocks = total_blocks - free_blocks;
  int used_inodes = InodeAllocator::instance().countUsed();

  fprintf(stdout, "+------------------------- volume usage ---------------------------+\n");
  fprintf(stdout, "[blocks]total%d [used]%d [free]%d [block_size]%d\n", total_blocks, used_blocks,
          free_blocks, BLOCK_SIZE);
  fprintf(stdout, "[inodes]total%d [used]%d [free]%d\n", MAX_INODE_NUMBER - 1, used_inodes,
          MAX_INODE_NUMBER - 1 - used_inodes);
  fprintf(stdout, "[max_file_size]%d\n", MAX_FILE_SIZE);
  fprintf(stdout, "+------------------------------------------------------------------+\n");
}

bool CloseFileSystem() { return VolumeManager::instance().close(); }

bool FormatFileSystem(const char *file_name) { return VolumeManager::instance().format(file_name); }

bool OpenFileSystem(const char *file_name) { return VolumeManager::instance().open(file_name); }

void ShowDiskUsage() { VolumeManager::instance().showUsage(); }
