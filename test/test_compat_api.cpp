#include <cassert>
#include <cstring>
#include "head.h"

int main() {
  assert(FormatFileSystem(root_path));
  assert(LogIn("root", "root"));
  SetLogEnabled(false);

  assert(CreateDir("dst"));
  assert(CreateFile("note"));
  int note = OpenFile("note", "rw");
  assert(note > 0);
  assert(Write(note, 0, 5, "hello") == 5);

  char content[6] = {};
  assert(Read(note, 0, 5, content) == 5);
  assert(strcmp(content, "hello") == 0);
  assert(CloseFile("note"));

  assert(Link("note", "alias"));
  assert(GetLinkCount(note) == 2);
  assert(DeleteFile("alias"));
  assert(GetLinkCount(note) == 1);

  assert(Copy("note", "dst"));
  assert(Open("/dst/note") > 0);
  assert(Rename("note", "renamed"));
  assert(Move("renamed", "dst"));
  assert(Open("/dst/renamed") == note);

  SetMode(note, 0640);
  SetGroupName(note, "root");
  PutInode(note, true);
  assert(GetMode(note) == 0640);
  assert(strcmp(GetGroupName(note), "root") == 0);

  assert(CloseFileSystem());
  return 0;
}
