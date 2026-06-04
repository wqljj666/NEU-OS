#include <stdio.h>
#include <string>
#include "block_allocator.h"
#include "file_store.h"
#include "inode_allocator.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"

VolumeManager &VolumeManager::instance() {
  static VolumeManager manager;
  return manager;
}

void VolumeManager::initializeSuperBlock() {
  superBlock *super = VirtualDisk::instance().superBlockAt();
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

  initializeSuperBlock();
  initializeSystemFiles();
  initializeDefaultUsers();
  disk.flushAll();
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

  superBlock *super = disk.superBlockAt();
  Session::instance().reset(super->root_dir_id, super->user_info_id);
  return true;
}

bool VolumeManager::close() { return VirtualDisk::instance().close(); }

VolumeUsageInfo VolumeManager::usageInfo() const {
  int total_blocks = MAX_BLOCK_NUMBER - 1;
  int free_blocks = BlockAllocator::instance().countFree();
  int used_blocks = total_blocks - free_blocks;
  int used_inodes = InodeAllocator::instance().countUsed();

  VolumeUsageInfo usage;
  usage.total_blocks = total_blocks;
  usage.used_blocks = used_blocks;
  usage.free_blocks = free_blocks;
  usage.block_size = BLOCK_SIZE;
  usage.total_inodes = MAX_INODE_NUMBER - 1;
  usage.used_inodes = used_inodes;
  usage.free_inodes = MAX_INODE_NUMBER - 1 - used_inodes;
  usage.max_file_size = MAX_FILE_SIZE;
  return usage;
}

void VolumeManager::showUsage() const {
  VolumeUsageInfo usage = usageInfo();
  fprintf(stdout, "[blocks]total%d [used]%d [free]%d [block_size]%d\n", usage.total_blocks,
          usage.used_blocks, usage.free_blocks, usage.block_size);
  fprintf(stdout, "[inodes]total%d [used]%d [free]%d\n", usage.total_inodes, usage.used_inodes,
          usage.free_inodes);
  fprintf(stdout, "[max_file_size]%d\n", usage.max_file_size);
}

bool CloseFileSystem() { return VolumeManager::instance().close(); }

bool FormatFileSystem(const char *file_name) { return VolumeManager::instance().format(file_name); }

bool OpenFileSystem(const char *file_name) { return VolumeManager::instance().open(file_name); }

void ShowDiskUsage() { VolumeManager::instance().showUsage(); }
