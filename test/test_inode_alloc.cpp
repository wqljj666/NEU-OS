#include <cassert>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);

  int inode_id = NewFile(FILE_TYPE, "empty", "root");
  assert(inode_id > 0);
  for (int index : GetInode(inode_id)->first_index) {
    assert(index == 0);
  }

  int first_block = AllocDataBlock();
  int second_block = AllocDataBlock();
  assert(first_block > 0);
  assert(second_block == inode_id);
  ReleaseDataBlock(second_block);
  ReleaseDataBlock(first_block);

  assert(RemoveFile(inode_id));
  int reused_inode = AllocInode();
  assert(reused_inode == inode_id);
  ReleaseInode(reused_inode);

  CloseFileSystem();
  return 0;
}
