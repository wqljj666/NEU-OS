#include <cassert>
#include <vector>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);

  assert(CreateFile("sparse"));
  int index = OpenFile("sparse", "rw");
  assert(index > 0);
  assert(Write(index, 0, 4, "seed") == 4);
  assert(Write(index, 45056, 4, "tail") == 4);

  std::vector<char> content(45060, '?');
  assert(Read(index, 0, static_cast<int>(content.size()), content.data()) ==
         static_cast<int>(content.size()));
  assert(content[0] == 's');
  assert(content[3] == 'd');
  for (int i = 4; i < 45056; ++i) {
    assert(content[i] == '\0');
  }
  assert(content[45056] == 't');
  assert(content[45059] == 'l');

  CloseFileSystem();
  return 0;
}
