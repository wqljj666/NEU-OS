#include <cassert>
#include <string>
#include "head.h"

int main() {
  FormatFileSystem(root_path);
  LogIn("root", "root");
  SetLogEnabled(false);
  CreateFile("a");

  for (int i = 0; i < 100; ++i) {
    std::string link_name = "link_" + std::to_string(i);
    assert(Link("a", link_name.c_str()));
    assert(GetLinkCount(Open("a")) == 2);
    assert(DeleteFile(link_name.c_str()));
    assert(GetLinkCount(Open("a")) == 1);
  }

  CloseFileSystem();
  return 0;
}
