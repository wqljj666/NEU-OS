#include <stdio.h>
#include <algorithm>
#include <string>
#include <vector>
#include "access_control.h"
#include "directory_store.h"
#include "file_store.h"
#include "filesystem.h"
#include "path_resolver.h"
#include "session.h"
#include "user_manager.h"
#include "virtual_disk.h"

// 【模块定位】本文件实现 FileSystem 中会修改命名空间的操作：
// create/mkdir/delete/deldir/rename/link/copy/move。
// “命名空间”可以理解为目录树中的名字关系，也就是目录文件里的 dirEntry。
// 这些操作的共同点是：先通过 PathResolver 找到父目录或目标 inode，
// 再检查父目录 w/x 权限，最后插入、删除或修改“文件名 -> inode号”的目录项。
// 【答辩可讲】这里体现了“目录项负责名字，inode 负责属性和数据块地址”的设计。

// 【验收讲解】createFile 对应 create 命令：
// 1. resolveParent 找到父目录 inode 和新文件名；
// 2. 检查父目录 w/x 权限，因为创建文件本质是增加目录项；
// 3. 检查重名和保留名；
// 4. FileStore::create 分配 inode；
// 5. DirectoryStore::insert 写入“文件名 -> inode号”；
// 6. 如果有初始内容，再写入数据块。
bool FileSystem::createFile(const std::string &path, const std::string &initial_content) {
  // create 的完整流程：解析父目录 -> 检查目录写/执行权限 -> 分配 inode ->
  // 插入目录项 -> 可选写入初始内容。任何一步失败都要回滚已分配资源。
  int parent = -1;
  std::string name;

  // 1. resolveParent 不解析出“目标文件 inode”，因为新文件还不存在。
  // 它只负责得到父目录 inode 和最后一级文件名，供后续插入 dirEntry。
  if (!PathResolver::instance().resolveParent(path.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  // 2. 这里检查的是父目录权限，而不是新文件权限。
  // 调用access类函数
  // create 的本质是向父目录文件追加或复用一个 dirEntry，所以需要 w；
  // 路径能够到达该父目录还需要 x。
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  // 3. 同一个目录文件中不能出现两个同名 dirEntry，否则路径解析会产生歧义。
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "当前目录已经有%s\n", name.c_str());
    return false;
  }
  // 4. "." 和 ".." 在本项目中由 PathResolver 动态解释，不作为真实目录项创建。
  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  // 5. 分配inode
  // FileStore::create 只分配并初始化 inode，不负责写父目录项。
  // 这一步结束后文件还没有名字，只有 inode 号。
  int inode_id =
      FileStore::instance().create(FILE_TYPE, name.c_str(),
                                   UserManager::instance().currentUser().user_name);
  if (inode_id <= 0) {
    return false;
  }

  // 6.插入目录项：让文件名真正出现在目录里。
  // 把“文件名 -> inode号”写入父目录文件。到这里，新文件才真正出现在目录树中。
  // 如果目录项插入失败，必须释放刚分配的 inode，避免出现不可达 inode。
  if (!DirectoryStore::instance().insert(  //DirectoryStore::insert(parent, entry) 把这个目录项写入父目录文件。
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(inode_id);
    return false;
  }

  //7. 如果有初始内容，再写入数据块
  // create 支持可选初始内容：先建立 inode 和目录项，再写入数据块。
  // 写入失败时调用 deleteFile 回滚目录项和 inode，保持目录树一致。
  //
  // 如果用户输入：
  // create a.txt hello
  // 那么：
  // initial_content = "hello"
  // 系统会调用：
  // rawWrite(inode_id, 0, 5, "hello")
  // 意思是：
  // 从 a.txt 这个 inode 对应文件的第 0 字节开始，写入 5 个字节 hello
  if (!initial_content.empty() &&
      FileStore::instance().rawWrite(inode_id, 0, static_cast<int>(initial_content.size()),
                                     initial_content.c_str()) !=
          static_cast<int>(initial_content.size())) {
    fprintf(stderr, "初始化文件内容失败\n");
    deleteFile(path);
    return false;
  }
  return true;
}



bool FileSystem::createDirectory(const std::string &path) {
  // 【验收讲解】mkdir/makeDirectory 的流程和 createFile 类似：
  // 1. 解析父目录和新目录名；
  // 2. 检查父目录 w/x 权限，因为创建目录也是增加父目录项；
  // 3. 检查是否重名；
  // 4. 分配 DIR_TYPE inode；
  // 5. 设置 parent_inode，供 ".." 和 currentPath 使用；
  // 6. 把“目录名 -> inode号”插入父目录。
  // "." 和 ".." 不作为目录项存储，而是通过 PathResolver 动态合成。
  // 【答辩可讲】目录也是文件，区别只是 inode.type 为 DIR_TYPE，
  // 目录文件的数据块中保存的是 dirEntry 数组，而不是普通文本内容。


// 1.先解析父目录
// 假设你输入：
// mkdir /usr1/docs
// 那么解析结果是：
// parent = /usr1 的 inode 号
// name = "docs"
// 这里同样使用 resolveParent()
  int parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(path.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }


//2. 检查父目录权限
// 检查的是父目录的：
// 02 = 写权限 w
// 01 = 执行/穿越权限 x
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }

//3.检查重名
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "目录下已存在相同名字\n");
    return false;
  }

//4.禁止.和..
  if (name == "." || name == "..") {
    fprintf(stderr, "被占用的目录名\n");
    return false;
  }

  //5. 创建目录同样先分配 inode。目录刚创建时 length=0，表示暂时没有子目录项。
  //和创建普通文件非常像，都会调用 FileStore::create() 分配 inode。
  //区别在于类型不同。普通文件：FILE_TYPE，目录文件：DIR_TYPE。目录也是文件，只是它的数据内容不是普通文本，而是目录项数组。
  //目录的数据块后续会被 DirectoryStore 解释成 dirEntry 数组，而不是普通文本。
  int inode_id = FileStore::instance().create(DIR_TYPE, name.c_str(),
                                               UserManager::instance().currentUser().user_name);
  if (inode_id < 0) {
    return false;
  }

  //6.设置父目录 inode
  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  // 本项目通过 parent_inode 回到父目录。
  // currentPath、cd ..、目录环检查都依赖这个父指针。
  node->parent_inode = parent;


  // 7.将新目录挂接到父目录。
  //没有这条目录项，即使 inode 存在，用户也无法通过路径访问它。
  if (!DirectoryStore::instance().insert(
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(inode_id);
    return false;
  }
  VirtualDisk::instance().flushInode(node->id);
  return true;
}

bool FileSystem::deleteFile(const std::string &path) {
  // 【验收讲解】deleteFile 对应 delete/delfile/unlink：
  // 1. 解析目标路径，得到父目录、目录项下标和目标 inode；
  // 2. 检查父目录 w/x 权限，因为删除文件本质是修改父目录项；
  // 3. 检查当前用户是否有管理该 inode 的权限；
  // 4. 清除父目录中的目录项；
  // 5. link_count--；
  // 6. 如果 link_count 为 0，才释放数据块和 inode。
  // 注意：删除的是父目录中的名字，硬链接仍存在时文件数据不能释放。

//1. 路径解析
// 这里不仅要找到目标文件的 inode，还要找到：
// parent：父目录 inode
// entry_index：目标文件在父目录目录项数组中的位置
// inode_id：目标文件 inode
  int entry_index = -1;
  int parent = -1;
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  
//2.确认为文件
//三个判断：
// inode_id < 0：路径没找到
// entry_index < 0：父目录中没有对应目录项
// type == DIR_TYPE：目标是目录，不应该用 deleteFile 删除
  if (inode_id < 0 || entry_index < 0 ||
      VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "不存在的文件。\n");
    return true;
  }

//3.检查父目录权限
//delete 检查父目录 w/x 权限，因为删除文件本质上是从父目录文件中移除 dirEntry。
//需要允许进入和修改
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }

//4.检查当前文件管理权限
//检查当前用户能不能管理这个文件（chmod赋予）
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);

  //5 链接计数减一
  // 删除文件名先减少链接计数；只有最后一个硬链接被删除时才释放 inode 和块。
  // 注意：这里删除的是目录项，不一定马上删除文件数据。
  // 如果 link_count 仍大于 0，说明还有其它名字指向同一个 inode。
  int count = --node->link_count;

  //6 清除父目录目录项
  // DirectoryStore::clear() 删除的是名字映射，不一定释放 inode。
  if (!DirectoryStore::instance().clear(parent, entry_index)) {
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }

  //7 如果 link_count == 0，真正释放
  if (count == 0) {
    // link_count 归零，说明目录树中已经没有名字能找到这个 inode，可以释放所有数据块和 inode。
    FileStore::instance().remove(node->id);
    Session::instance().closeFile(inode_id);
    fprintf(stdout, "删除文件%s\n", path.c_str());
  } else {
    // 8 如果 link_count > 0，只删除链接
    // 仍有硬链接存在，只刷回新的 link_count，不能释放数据块。
    fprintf(stdout, "删除链接%s %d\n", path.c_str(), node->id);
    VirtualDisk::instance().flushInode(node->id);
  }
  return true;
}

//【】validateDirectoryTree
// 检查当前目录 w/x 权限
//   ↓
// 遍历当前目录所有目录项
//   ↓
// 跳过空目录项和 USER_TYPE 系统文件
//   ↓
// 如果是普通文件：检查 canManage
//   ↓
// 如果是子目录：检查 canManage，并递归 validateDirectoryTree
bool FileSystem::validateDirectoryTree(int inode_id) const {
  // 递归删除前先完整检查权限。这样可以避免删到一半才发现子目录无权限，
  // 导致目录树处于半删除状态。
  // 本项目 deldir 支持递归删除，所以这里不是简单“判空”，而是先确认整棵树都可管理。
  
  // 1 检查当前目录 w/x 权限
  if (!requireDirectoryAccess(inode_id, 02 | 01)) {
    return false;
  }

  inode *directory = VirtualDisk::instance().inodeAt(inode_id);
  if (directory->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  int entries = DirectoryStore::instance().entryCount(inode_id);
  //2 遍历当前目录所有目录项
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    //3 如果是普通文件：检查 canManage
    if (!DirectoryStore::instance().read(inode_id, i, &entry) || entry.file_id <= 0 ||
        VirtualDisk::instance().inodeAt(entry.file_id)->type == USER_TYPE) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    //4 如果是子目录：检查 canManage，
    //并递归 validateDirectoryTree
    if (!AccessControl::instance().canManage(node->id) ||
        (node->type == DIR_TYPE && !validateDirectoryTree(node->id))) {
      // 任何一个子项不可管理，都拒绝整次删除，避免目录树被删除一半。
      return false;
    }
  }
  return true;
}

//【】真正递归释放目录树。
// 遍历目录中的每个 dirEntry
//   ↓
// 如果是子目录：
//       递归 removeDirectoryContents(child)
//       清除当前目录中的子目录项
//       FileStore::remove(child_inode)
//   ↓
// 如果是普通文件：
//       清除当前目录中的文件项
//       link_count--
//       如果 link_count == 0：
//           FileStore::remove(file_inode)
//           Session::closeFile(file_inode)
//       否则：
//           flushInode(file_inode)
bool FileSystem::removeDirectoryContents(int inode_id) {
  // 真正递归释放目录树。文件按 link_count 判断是否释放 inode；
  // 子目录没有硬链接语义，清目录项后直接释放。
  int entries = DirectoryStore::instance().entryCount(inode_id);
  for (int i = 0; i < entries; ++i) {
    dirEntry entry;
    if (!DirectoryStore::instance().read(inode_id, i, &entry) || entry.file_id <= 0) {
      continue;
    }

    inode *node = VirtualDisk::instance().inodeAt(entry.file_id);
    if (node->type == DIR_TYPE) {
      //1 子目录先递归清空，再从当前目录清除它的 dirEntry，最后释放目录 inode。
      removeDirectoryContents(node->id);
      DirectoryStore::instance().clear(inode_id, i);
      FileStore::instance().remove(node->id);
    } else {
      //2 普通文件仍遵循硬链接规则：清目录项后根据 link_count 判断是否释放数据。
      DirectoryStore::instance().clear(inode_id, i);

      int count = --node->link_count;
      if (count == 0) {
        //硬链接数为0，清理
        FileStore::instance().remove(node->id);
        Session::instance().closeFile(node->id);
      } else {
        //不为0，flush
        VirtualDisk::instance().flushInode(node->id);
      }
    }
  }
  return true;
}

// 【】deleteDirectory()：递归删除的外层入口
bool FileSystem::deleteDirectory(const std::string &path) {
  // 【验收讲解】deldir 是递归删除目录树，而不是只删除空目录。
  // 本项目删除目录前会先递归检查整棵树的权限，避免删到一半才失败。
  // 同时拒绝删除当前目录或其祖先目录，否则 Session.currentDirectory 会悬空，
  // 后续路径解析会失去可靠的起点。

  //1 三个参数
  // inode_id：要删除的目录 inode
  // parent：它的父目录 inode
  // entry_index：它在父目录目录项数组中的位置  // 删除目录既需要目标目录 inode，也需要父目录和目录项位置。
                                             // 因为最后要从父目录文件中删除“目录名 -> inode号”的映射。
  int entry_index = -1;
  int parent = -1;
  int inode_id = PathResolver::instance().resolve(path.c_str(), &entry_index, &parent);
  
  if (inode_id < 0 || entry_index < 0) {
    fprintf(stderr, "目录不存在\n");
    return true;
  }
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }

  //2 先做全树预检查，再执行真实删除，避免出现“前半部分删了、后半部分无权限”的中间状态。
  if (!validateDirectoryTree(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (PathResolver::instance().isAncestorOrSelf(inode_id,
                                                Session::instance().currentDirectory())) {
    //3 如果删除当前目录或其祖先，Session.currentDirectory 会指向已释放 inode。
    // 因此这里主动拒绝，保证相对路径解析仍有可靠起点。
    fprintf(stderr, "不能删除当前目录或其上级目录\n");
    return false;
  }

  inode *directory = VirtualDisk::instance().inodeAt(inode_id);
  if (directory->type != DIR_TYPE) {
    fprintf(stderr, "该文件不是目录");
    return true;
  }

  //4 先递归清理目录内部，再删除父目录中的目录项，最后释放目录 inode。
  removeDirectoryContents(inode_id);
  if (!DirectoryStore::instance().clear(parent, entry_index)) {
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }
  VirtualDisk::instance().flushInode(directory->id);
  return FileStore::instance().remove(inode_id);
}

bool FileSystem::rename(const std::string &source, const std::string &destination) {
  // 【验收讲解】rename 修改的是目录项中的名字，必要时也会跨目录移动目录项。
  // 如果源和目标父目录相同，只改写原目录项；如果父目录不同，
  // 就在新父目录插入目录项，再从旧父目录清除目录项。
  // 跨目录移动目录时必须更新 parent_inode，并拒绝移动到自身子树内，避免目录环。
  int source_entry = -1;
  int source_parent = -1;
  int inode_id = PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  if (!requireDirectoryAccess(source_parent, 02 | 01)) {
    return false;
  }

  int destination_parent = -1;
  std::string name;
  if (!PathResolver::instance().resolveParent(destination.c_str(), &destination_parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(destination_parent, name.c_str()) >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }
  if (name.size() >= MAX_NAME_LENGTH) {
    fprintf(stderr, "文件名过长\n");
    return false;
  }

  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (source_parent != destination_parent) {
    // 目录跨父目录移动时，如果目标父目录在源目录的子树中，会形成环。
    // 这会破坏 currentPath/tree 依赖的 parent_inode 链。
    if (node->type == DIR_TYPE &&
        PathResolver::instance().isAncestorOrSelf(inode_id, destination_parent)) {
      fprintf(stderr, "目录不能移动到自身或子目录\n");
      return false;
    }

    int destination_entry = -1;
    dirEntry entry = DirectoryStore::instance().makeEntry(inode_id, name.c_str());
    // 先插入新目录项，再删除旧目录项；如果删除旧项失败，会回滚新项。
    if (!DirectoryStore::instance().insert(destination_parent, entry, &destination_entry)) {
      fprintf(stderr, "目录空间不足\n");
      return false;
    }
    if (!DirectoryStore::instance().clear(source_parent, source_entry)) {
      DirectoryStore::instance().clear(destination_parent, destination_entry);
      fprintf(stderr, "目录项删除失败\n");
      return false;
    }
    if (node->type == DIR_TYPE) {
      // 目录移动后 parent_inode 必须同步更新，否则 cd .. 和 currentPath 会指向旧父目录。
      node->parent_inode = destination_parent;
    }
  } else if (source_entry >= 0 &&
             !DirectoryStore::instance().write(
                 source_parent, source_entry,
                 DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录项写入失败\n");
    return false;
  }

  VirtualDisk::instance().flushInode(node->id);
  return true;
}


//link()：硬链接
//
bool FileSystem::link(const std::string &source, const std::string &destination) {
  // 【验收讲解】link 创建硬链接，不复制数据。
  // 它只是在目标父目录中新增一个 dirEntry，让新名字指向源文件同一个 inode；
  // 同时把 link_count 加一。之后任意一个名字读到的都是同一份数据块。
  // 【答辩可讲】delete 是否真正释放数据，取决于 link_count 是否归零。

  //1 解析源文件
  //link 首先解析源路径，得到源文件 inode
  //硬链接不需要读取源文件内容，所以这里不需要像 copy 一样 rawRead
  int inode_id = PathResolver::instance().resolve(source.c_str());
  if (inode_id < 0) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  //2 解析目标父目录和新名字
  int parent = -1;
  std::string name;
  // 目标路径同样拆成“父目录 + 新链接名”，因为 link 本质是修改目标父目录项。
  if (!PathResolver::instance().resolveParent(destination.c_str(), &parent, &name)) {
    fprintf(stderr, "路径不存在\n");
    return false;
  }

  //3 检查目标父目录权限和重名
  if (!requireDirectoryAccess(parent, 02 | 01)) {
    return false;
  }
  if (DirectoryStore::instance().find(parent, name.c_str()) >= 0) {
    fprintf(stderr, "文件已存在\n");
    return false;
  }

  //4 只允许普通文件链接。不允许目录硬链接
  inode *node = VirtualDisk::instance().inodeAt(inode_id);
  if (node->type != FILE_TYPE) {
    // 当前实现只支持普通文件硬链接，避免目录硬链接造成目录环和遍历歧义。
    fprintf(stderr, "暂不支持该类型链接\n");
    return false;
  }

  //5 插入新目录项，指向同一个 inode
  //调用insert
  if (!DirectoryStore::instance().insert(
          parent, DirectoryStore::instance().makeEntry(inode_id, name.c_str()))) {
    fprintf(stderr, "目录空间不足\n");
    return false;
  }

  //6 增加链接计数
  // 目录项插入成功后再增加 link_count，保证 inode 计数与可达名字数量一致。
  //因为多了一个目录项指向这个 inode，所以：link_count++
  // 如果原来：link_count = 1
  // 硬链接后：link_count = 2
  // 以后删除其中一个名字时，只会把 link_count 减回 1，不会释放数据。
  ++node->link_count;
  VirtualDisk::instance().flushInode(node->id);
  return true;
}

//copy()：复制文件
//
bool FileSystem::copy(const std::string &source, const std::string &destination_directory) {
  // 【验收讲解】copy 与 hard link 的区别非常适合验收展示：
  // link 是多个名字共享一个 inode；copy 是创建新 inode 和新数据块。

  // 因此 copy 完成后，源文件和副本的 inode/link_count/数据块可以独立变化。
  // 这里不要求源文件处于用户打开表中，避免“关闭文件不能复制”的旧问题。

  //1 解析源文件
  // 拿到三个东西：
  // source_inode：源文件 inode
  // source_parent：源文件父目录
  // source_entry：源文件在父目录中的目录项位置，后面要从源目录项里读取源文件名。
  int source_entry = -1;
  int source_parent = -1;
  int source_inode =
      PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (source_inode < 0 || VirtualDisk::instance().inodeAt(source_inode)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  //2 解析目标目录
  // 目标必须是目录，因为 copy 命令语义是“复制到某个目录下，沿用源文件名”。
  int destination_inode = PathResolver::instance().resolve(destination_directory.c_str());
  if (destination_inode < 0 ||
      VirtualDisk::instance().inodeAt(destination_inode)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_inode, 02 | 01)) {
    return false;
  }

  //3 读取源目录项，拿到源文件名
  dirEntry source_directory_entry;
  // 读取源目录项是为了得到源文件名；文件名在目录项中，不在 inode 中。
  if (source_entry < 0 ||
      !DirectoryStore::instance().read(source_parent, source_entry, &source_directory_entry)) {
    fprintf(stderr, "源目录项读取失败\n");
    return false;
  }

  inode *source_node = VirtualDisk::instance().inodeAt(source_inode);
  if (source_node->type != FILE_TYPE) {
    fprintf(stderr, "暂不支持该类型复制\n");
    return false;
  }
  if (DirectoryStore::instance().find(destination_inode, source_directory_entry.file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  //4 创建新的 inode
  // 为副本创建全新的 inode。接下来 rawRead/rawWrite 会复制内容，分配新的数据块。
  //硬链接是：新目录项 -> 原 inode
  // copy 是：新目录项 -> 新 inode
  int destination_file = FileStore::instance().create(
      FILE_TYPE, source_directory_entry.file_name, UserManager::instance().currentUser().user_name);
  if (destination_file <= 0) {
    return false;
  }

  //5 检查源文件读权限
  //如果没权限，刚刚创建的新 inode 要回收
  if (!AccessControl::instance().canRead(source_node->id)) {
    fprintf(stderr, "无权限\n");
    FileStore::instance().remove(destination_file);
    return false;
  }

  //6 循环复制数据

  //逻辑是：
  // 从源文件 offset 位置读一块
  // ↓
  // 写入目标文件同样 offset 位置
  // ↓
  // offset 后移
  // ↓
  // 直到复制完整个文件
  // 这里用 BLOCK_SIZE 作为缓冲区大小，每次最多复制一块。
  // rawRead 会通过源 inode 和 BlockMapper 找到源数据块。
  // rawWrite 会给目标 inode 分配新数据块，然后写入内容

  // 按块复制，既能处理大文件，也能避免依赖用户是否已经 open 源文件。
  // rawRead/rawWrite 绕过 Session 打开表，但仍只在 FileSystem 已经做完权限判断后使用。
  std::vector<char> buffer(BLOCK_SIZE);
  for (int offset = 0; offset < source_node->length;) {
    int chunk = std::min(BLOCK_SIZE, source_node->length - offset);
    int read_size = FileStore::instance().rawRead(source_node->id, offset, chunk, buffer.data());
    if (read_size != chunk ||
        FileStore::instance().rawWrite(destination_file, offset, read_size, buffer.data()) !=
            read_size) {
      fprintf(stderr, "复制文件失败\n");
      FileStore::instance().remove(destination_file);
      return false;
    }
    offset += read_size;
  }

  //7 复制完成后再插入目录项
  // 内容复制成功后才把副本挂入目标目录；失败时删除新 inode，不留下半成品文件名。
  //顺序：代码是先创建目标 inode、复制内容，最后才插入目录项。
  if (!DirectoryStore::instance().insert(
          destination_inode,
          DirectoryStore::instance().makeEntry(destination_file, source_directory_entry.file_name))) {
    fprintf(stderr, "目录空间不足\n");
    FileStore::instance().remove(destination_file);
    return false;
  }
  VirtualDisk::instance().flushInode(destination_file);
  VirtualDisk::instance().flushInode(source_node->id);
  return true;
}


//move()：移动普通文件
//
bool FileSystem::move(const std::string &source, const std::string &destination_directory) {
  // 【验收讲解】move 在同一文件卷内更接近目录项调整，而不是复制数据。
  // 当前实现移动普通文件：从旧父目录清除源目录项，在目标目录插入同一个 inode 的目录项。
  // 因为 inode 不变，所以数据块不需要搬迁；目标目录中保留原文件名。

  //1 解析源文件
  //拿到：
  // inode_id：源文件 inode
  // source_parent：源父目录 inode
  // source_entry：源目录项位置
  int source_entry = -1;
  int source_parent = -1;
  int inode_id = PathResolver::instance().resolve(source.c_str(), &source_entry, &source_parent);
  if (inode_id < 0 || VirtualDisk::instance().inodeAt(inode_id)->type == DIR_TYPE) {
    fprintf(stderr, "不存在该文件\n");
    return false;
  }

  //2 检查源文件管理权限和源父目录权限
  if (!AccessControl::instance().canManage(inode_id)) {
    fprintf(stderr, "无权限\n");
    return false;
  }
  // 源文件所在父目录要允许删除目录项，因此需要 w/x 权限。
  if (!requireDirectoryAccess(source_parent, 02 | 01)) {
    return false;
  }

  //3 解析目标目录并检查权限
  // 目标必须是目录，并且需要允许插入新目录项（目标目录也要有 w/x 权限）。
  int destination_inode = PathResolver::instance().resolve(destination_directory.c_str());
  if (destination_inode < 0 ||
      VirtualDisk::instance().inodeAt(destination_inode)->type != DIR_TYPE) {
    fprintf(stderr, "不存在目录\n");
    return false;
  }
  if (!requireDirectoryAccess(destination_inode, 02 | 01)) {
    return false;
  }

  //4 读取源目录项，保留原文件名
  dirEntry source_directory_entry;
  // 读取源目录项是为了取得原文件名；move 不改名，只改变目录项所在父目录。
  if (source_entry < 0 ||
      !DirectoryStore::instance().read(source_parent, source_entry, &source_directory_entry)) {
    fprintf(stderr, "源目录项读取失败\n");
    return false;
  }
  if (DirectoryStore::instance().find(destination_inode, source_directory_entry.file_name) >= 0) {
    fprintf(stderr, "目录中已有该文件\n");
    return false;
  }

  //5 在目标目录插入新目录项
  int destination_entry = -1;
  // 先插入目标目录项，再清除源目录项；如果清除失败，回滚目标目录项。
  // 这样可以避免文件名在异常路径中彻底丢失。
  if (!DirectoryStore::instance().insert(
          destination_inode, DirectoryStore::instance().makeEntry(inode_id,
                                                                  source_directory_entry.file_name),
          &destination_entry)) {
    fprintf(stderr, "目录空间不足\n");
    return false;
  }

  //6 删除源目录项；失败则回滚
  if (!DirectoryStore::instance().clear(source_parent, source_entry)) {
    DirectoryStore::instance().clear(destination_inode, destination_entry);//如果删除旧目录项失败，代码会把刚刚插入目标目录的目录项也清掉：
    fprintf(stderr, "目录项删除失败\n");
    return false;
  }
  return true;
}
