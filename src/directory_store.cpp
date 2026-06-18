#include <string.h>
#include "directory_store.h"
#include "file_store.h"
#include "virtual_disk.h"

// DirectoryStore 只负责目录项插入、删除、查找和列出，不做权限判断；
// 【验收讲解】目录在本系统中也是一种文件。
// 它的 inode 类型是 DIR_TYPE，数据区保存的是 dirEntry 数组；
// 每个 dirEntry 只保存“文件名 -> inode号”，不保存文件完整内容。
// 权限由 FileSystem 调用前检查。


// 【模块定位】DirectoryStore 是目录文件的专用读写层。
// 普通文件的数据块保存用户内容；目录文件的数据块保存 dirEntry 数组。
// dirEntry 只保存“文件名 + inode号”，不保存 owner/mode/length/address 等完整属性。
// 这些完整属性都在 inode 中，文件内容的位置也由 inode + BlockMapper 管理。

DirectoryStore &DirectoryStore::instance() {
  static DirectoryStore store;
  return store;
}


//1 entryCount()：一个目录里有多少目录项
// 目录项数量 = 目录文件长度 / 每个 dirEntry 的大小
int DirectoryStore::entryCount(int directory_inode) const {
  // 目录项数量由目录 inode.length 推出。目录文件增长/截断，本质上就是 length 变化。
  if (directory_inode <= 0 || VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE) {
    return 0;
  }
  return VirtualDisk::instance().inodeAt(directory_inode)->length /
         static_cast<int>(sizeof(dirEntry));
}

//2 read()：读取第几个目录项
//DirectoryStore::read() 把目录 inode 当作普通文件来读。区别只是它每次读取的不是普通文本，而是一个固定大小的 dirEntry。
//底层仍然通过 FileStore::rawRead() 读取数据块。
bool DirectoryStore::read(int directory_inode, int entry_index, dirEntry *entry) const {
  // 读取第 entry_index 个目录项时，把“目录项下标”转换为目录文件内的字节偏移。
  // 底层仍通过 FileStore::rawRead 读取，这说明目录确实是按文件方式存放的。
  if (directory_inode <= 0 || entry_index < 0 || entry == nullptr) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int byte_pos = entry_index * static_cast<int>(sizeof(dirEntry));
  if (n->type != DIR_TYPE || byte_pos + static_cast<int>(sizeof(dirEntry)) > n->length) {
    return false;
  }

  memset(entry, 0, sizeof(dirEntry));
  return FileStore::instance().rawRead(directory_inode, byte_pos, sizeof(dirEntry),
                                       reinterpret_cast<char *>(entry)) == sizeof(dirEntry);
}

//3 find()：在目录中找某个名字——>拓展为路径解析
int DirectoryStore::find(int directory_inode, const char *name, int *entry_index) const {
  // 【验收讲解】find 是路径解析的基础操作：
  // PathResolver 每遇到一个路径分量，就在当前目录文件里调用 find 查找同名 dirEntry。
  // 找到后返回 file_id，也就是下一层对象的 inode 号。
  if (name == nullptr) {
    return -1;
  }

  // 线性扫描目录项，找到 name -> inode 的映射。目录项清空后 file_id <= 0，
  // 会被视为可复用空槽。
  int entries = entryCount(directory_inode);
  for (int i = 0; i < entries; ++i) {
    // 在某个目录 inode 里，逐个扫描目录项
    // 如果发现 entry.file_name == name
    // 就返回 entry.file_id，也就是 inode 号
    dirEntry entry;
    if (read(directory_inode, i, &entry) && entry.file_id > 0 &&
        strcmp(entry.file_name, name) == 0) {
      if (entry_index != nullptr) {
        *entry_index = i;
      }
      return entry.file_id;
    }
  }
  return -1;
}


std::string DirectoryStore::nameForInode(int directory_inode, int inode_id) const {
  // inode 自身不保存文件名；如果要从 inode 反推出名字，只能在父目录项中查找。
  // currentPath/tree 输出路径时会用到这个能力。
  int entries = entryCount(directory_inode);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (read(directory_inode, i, &entry) && entry.file_id == inode_id) {
      return entry.file_name;
    }
  }
  return "";
}

dirEntry DirectoryStore::makeEntry(int inode_id, const char *name) const {
  // 创建目录项时只写入 inode 号和短文件名。
  // 【答辩可讲】目录项负责名字，inode 负责属性和地址。
  dirEntry entry{};
  entry.file_id = inode_id;
  if (name != nullptr) {
    strncpy(entry.file_name, name, MAX_NAME_LENGTH - 1);
  }
  return entry;
}

bool DirectoryStore::write(int directory_inode, int entry_index, const dirEntry &entry) {
  // write 用于覆盖已有目录项，例如 rename 同目录改名，或 insert 复用删除留下的空槽。
  // 上层必须先检查父目录 w/x 权限；DirectoryStore 本身只做结构写入。
  if (directory_inode <= 0 ||
      VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE || entry_index < 0 ||
      entry_index >= entryCount(directory_inode)) {
    return false;
  }
  return FileStore::instance().rawWrite(directory_inode,
                                        entry_index * static_cast<int>(sizeof(dirEntry)),
                                        sizeof(dirEntry), reinterpret_cast<const char *>(&entry)) ==
         sizeof(dirEntry);
}

////4 insert()：向目录中插入目录项
//这个函数用于：create、mkdir、link、move、copy
bool DirectoryStore::insert(int directory_inode, const dirEntry &entry, int *entry_index) {
  // 【验收讲解】insert 用于 create/mkdir/link/move/copy 等操作。
  // 插入目录项就是修改父目录文件内容，因此权限检查在 FileSystem 层针对父目录完成。
  if (directory_inode <= 0 || VirtualDisk::instance().inodeAt(directory_inode)->type != DIR_TYPE) {
    return false;
  }

  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int entries = entryCount(directory_inode);

  // 1.优先复用目录删除留下的空槽，避免目录文件无意义增长。
  for (int i = 0; i < entries; ++i) {
    dirEntry current;
    if (read(directory_inode, i, &current) && current.file_id <= 0) {
      if (!write(directory_inode, i, entry)) {
        return false;
      }
      if (entry_index != nullptr) {
        *entry_index = i;
      }
      return true;
    }
  }

  // 2.没有空槽时追加一个新目录项，目录 inode.length 会由 rawWrite 扩展。
  if (FileStore::instance().rawWrite(directory_inode, n->length, sizeof(dirEntry),
                                     reinterpret_cast<const char *>(&entry)) != sizeof(dirEntry)) {
    return false;
  }
  if (entry_index != nullptr) {
    *entry_index = entries;
  }
  return true;
}

//6 trimEmptyTail()：删除尾部空目录项
void DirectoryStore::trimEmptyTail(int directory_inode) {
  // 删除尾部目录项后，如果目录末尾连续都是空槽，就缩短目录文件。
  // 这样目录跨块增长后再删除尾部项，可以通过 truncate 回收不再需要的目录数据块。
  inode *n = VirtualDisk::instance().inodeAt(directory_inode);
  int entries = entryCount(directory_inode);
  // 删除尾部目录项后及时截断目录文件，配合 BlockMapper 回收尾部块。
  while (entries > 0) {
    dirEntry entry;
    if (!read(directory_inode, entries - 1, &entry) || entry.file_id > 0) {
      break;
    }
    --entries;
  }

  int length = entries * static_cast<int>(sizeof(dirEntry));
  if (length != n->length) {
    FileStore::instance().truncate(directory_inode, length);
  }
}

//5 clear()：清除目录项
bool DirectoryStore::clear(int directory_inode, int entry_index) {
  // 删除文件/目录的第一步通常是从父目录中清除目录项。
  // 注意：清目录项只断开“名字 -> inode”的映射；是否释放 inode 由 FileSystem 根据
  // link_count 决定，这样才能实现硬链接。
  if (!write(directory_inode, entry_index, makeEntry(-1, ""))) {
    return false;
  }
  trimEmptyTail(directory_inode);
  return true;
}
