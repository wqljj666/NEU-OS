#include <cassert>
#include <string>
#include <vector>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);

  std::vector<char> buf(MAX_FILE_SIZE, 'a');
  bool reached_capacity = false;
  int complete_files = 0;

  for (int i = 0; i <= 100; ++i) {
    std::string s = std::to_string(i);
    if (!CreateFile(s.c_str())) {
      reached_capacity = true;
      break;
    }

    assert(OpenFile(s.c_str(), "rw") > 0);
    int written = Append(Open(s.c_str()), static_cast<int>(buf.size()), buf.data());
    CloseFile(s.c_str());

    if (written != MAX_FILE_SIZE) {
      reached_capacity = true;
      break;
    }
    ++complete_files;
  }

  assert(complete_files > 0);
  assert(reached_capacity);

  CloseFileSystem();
  return 0;
}
