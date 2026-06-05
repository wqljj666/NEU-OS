#include <stdio.h>
#include <cassert>
#include <vector>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);
  assert(CreateFile("a"));
  assert(OpenFile("a", "rw") > 0);

  std::vector<char> buf(MAX_FILE_SIZE, 'a');
  assert(Append(Open("a"), static_cast<int>(buf.size()), buf.data()) == MAX_FILE_SIZE);
  assert(Append(Open("a"), 1, "x") == 0);
  assert(GetInode(Open("a"))->length == MAX_FILE_SIZE);

  CloseFileSystem();
  return 0;
}
