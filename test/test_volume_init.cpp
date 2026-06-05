#include <cassert>
#include "block_allocator.h"
#include "fs_types.h"
#include "inode_allocator.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"
#include "volume_manager.h"

int main() {
  assert(VolumeManager::instance().format(root_path));

  VirtualDisk &disk = VirtualDisk::instance();
  superBlock *super = disk.superBlockAt();
  assert(super->magic == FS_MAGIC);
  assert(super->version == FS_FORMAT_VERSION);
  assert(super->block_size == BLOCK_SIZE);
  assert(super->inode_size == INODE_SIZE);
  assert(super->max_block_number == MAX_BLOCK_NUMBER);
  assert(super->max_inode_number == MAX_INODE_NUMBER);
  assert(super->root_dir_id > 0);
  assert(super->user_info_id > 0);
  assert(super->group_info_id > 0);
  assert(super->root_dir_id != super->user_info_id);
  assert(super->root_dir_id != super->group_info_id);
  assert(super->user_info_id != super->group_info_id);

  inode *root = disk.inodeAt(super->root_dir_id);
  inode *users = disk.inodeAt(super->user_info_id);
  inode *groups = disk.inodeAt(super->group_info_id);
  assert(root->type == DIR_TYPE && root->parent_inode == -1 && root->mode == DEFAULT_DIR_MODE);
  assert(users->type == USER_TYPE && users->parent_inode == -1 && users->mode == DEFAULT_FILE_MODE);
  assert(groups->type == USER_TYPE && groups->parent_inode == -1 &&
         groups->mode == DEFAULT_FILE_MODE);

  assert(Session::instance().currentDirectory() == super->root_dir_id);
  assert(Session::instance().isOpen(super->user_info_id));
  assert(Session::instance().canRead(super->user_info_id));
  assert(Session::instance().canWrite(super->user_info_id));

  UserManager &user_manager = UserManager::instance();
  assert(user_manager.exists("root"));
  assert(user_manager.exists("usr1"));
  assert(user_manager.exists("usr8"));
  assert(user_manager.inGroup("root", "root"));

  assert(InodeAllocator::instance().countUsed() == 3);
  assert(BlockAllocator::instance().countFree() == MAX_BLOCK_NUMBER - 3);
  assert(VolumeManager::instance().close());
  return 0;
}
