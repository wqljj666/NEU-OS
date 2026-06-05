#include <cassert>
#include <vector>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);

  std::vector<int> blocks;
  while (int block = AllocDataBlock()) {
    blocks.push_back(block);
  }

  assert(blocks.size() == static_cast<size_t>(MAX_BLOCK_NUMBER - 3));

  for (auto it = blocks.rbegin(); it != blocks.rend(); ++it) {
    ReleaseDataBlock(*it);
  }

  for (size_t i = 0; i < blocks.size(); ++i) {
    assert(AllocDataBlock() > 0);
  }
  assert(AllocDataBlock() == 0);

  CloseFileSystem();
  return 0;
}
