# NEU-OS 文件系统 v2 设计与使用说明

## 1. 项目简介

本项目使用 C++17 在 Linux 环境中模拟一个多用户、多级目录文件系统。程序使用本地文件 `MyFileSystem` 作为虚拟磁盘，在其上组织超级块、inode 区和数据块区，并提供接近命令行文件系统的交互方式。

项目在基础文件操作之外，还实现了多级路径、持久化、硬链接、复制与移动、二级索引、用户组、文件权限、目录权限、空间统计和 inode 信息展示等功能。

本项目没有使用面向对象的类层次。核心设计由 C 风格结构体、模块函数和少量全局运行状态组成。

## 2. 快速开始

### 2.1 编译

在项目根目录执行：

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v2
cmake -S . -B build -G "Unix Makefiles"
cmake --build build
```

### 2.2 手动运行

```bash
./build/FileSystem
```

首次运行时输入：

```text
是否初始化文件系统，若初始化，则之前的信息将消失!  Y/N
Y
请输入用户名: root
请输入密码: root
```

格式化后默认创建以下用户：

| 用户名 | 默认密码 | 父用户 |
| --- | --- | --- |
| `root` | `root` | `root` |
| `usr1` ... `usr8` | 与用户名相同 | `root` |

如果需要保留上一次运行的数据，程序启动后选择 `N`。

### 2.3 自动测试

```bash
./scripts/run_all_tests.sh
```

所有测试脚本都会操作同一份 `MyFileSystem` 和 `process_shared`，因此应顺序执行，不要并行运行。

### 2.4 验收演示

```bash
./scripts/demo_acceptance.sh
```

快速预演：

```bash
./scripts/demo_acceptance.sh --fast
```

自定义每一步之间的停顿时间：

```bash
DEMO_DELAY=1.5 ./scripts/demo_acceptance.sh
```

## 3. 目录结构

```text
NEU-OS-filesystem_v2/
├── CMakeLists.txt                 # CMake 构建配置
├── main.cpp                       # 命令解释器、交互循环、全局锁
├── include/
│   ├── head.h                     # 常量、结构体、跨模块函数声明
│   └── print.h                    # 终端颜色输出
├── src/
│   ├── disk.cpp                   # 虚拟磁盘、格式化、持久化、块分配
│   ├── file.cpp                   # inode、文件读写、多级索引、权限位
│   ├── directory.cpp              # 路径、目录、链接、复制、移动、stat
│   └── user.cpp                   # 登录、用户、用户组、所有者信息
├── scripts/
│   ├── run_all_tests.sh           # 全量黑盒测试入口
│   ├── demo_acceptance.sh         # 验收展示脚本
│   └── test_*.sh                  # 各功能专项测试
└── test/
    ├── test_alloc.cpp             # 底层块分配测试
    ├── test_link.cpp              # 链接相关测试
    ├── test_maxdisk.cpp           # 磁盘容量测试
    └── test_maxlength.cpp         # 文件长度测试
```

程序运行后会生成以下文件：

| 文件 | 作用 |
| --- | --- |
| `MyFileSystem` | 虚拟磁盘文件，保存文件系统数据 |
| `process_shared` | 进程间信号量使用的共享文件 |
| `test-logs/` | 黑盒测试和演示脚本生成的日志 |

这些运行时文件已经加入 `.gitignore`。

## 4. 总体设计

### 4.1 分层结构

系统大致分为四层：

| 层次 | 文件 | 主要职责 |
| --- | --- | --- |
| 命令解释层 | `main.cpp` | 解析用户输入，调用对应操作，输出命令提示符 |
| 目录与高级操作层 | `src/directory.cpp` | 路径解析、目录操作、链接、复制、移动、导入、`stat` |
| 文件与 inode 层 | `src/file.cpp` | 文件读写、权限位、多级索引、inode 创建与回收 |
| 虚拟磁盘层 | `src/disk.cpp` | 格式化、打开、关闭、块分配、块回收、`df/free` |

用户管理由 `src/user.cpp` 负责，依赖文件层保存用户表和用户组表。

### 4.2 文件卷组织

主要常量定义在 `include/head.h`：

| 常量 | 值 | 说明 |
| --- | --- | --- |
| `BLOCK_SIZE` | `4096` 字节 | 数据块大小 |
| `INODE_SIZE` | `128` 字节 | inode 大小 |
| `DISK_SIZE` | 约 `50MB` | 虚拟磁盘大小 |
| `MAX_FIRST_INDEX` | `11` | inode 中的直接块数量 |
| `MAX_SECOND_INDEX` | `1024` | 一个二级索引块可保存的块号数量 |
| `MAX_FILE_SIZE` | `4239360` 字节 | 单文件最大长度 |

虚拟磁盘布局如下：

```text
+----------------------+-------------------------+-------------------------+
| superBlock           | inode 区                | dataBlock 区             |
| 1 个 BLOCK_SIZE      | MAX_BLOCK_NUMBER 项     | MAX_BLOCK_NUMBER 项      |
+----------------------+-------------------------+-------------------------+
```

inode 与数据块共用编号。创建文件时，inode 编号对应的数据块会作为文件的第一个直接块，即：

```text
inode.first_index[0] == inode.id
```

这样可以减少编号共用造成的数据块浪费。

### 4.3 核心结构体

#### `inode`

inode 保存文件类型、编号、长度、链接计数、权限、所有者和数据块索引。

```cpp
typedef struct inode {
  file_type type;
  int id;
  int length;
  int link_cnt;
  union {
    int second_index;
    int last_dir;
    int link_inode;
  };
  char file_name[MAX_NAME_LENGTH];
  char owner_name[MAX_NAME_LENGTH];
  int first_index[MAX_FIRST_INDEX];
} inode;
```

联合体字段按文件类型解释：

| 字段 | 使用场景 |
| --- | --- |
| `second_index` | 普通文件的二级索引块编号 |
| `last_dir` | 目录的父目录 inode 编号 |
| `link_inode` | 链接文件指向的目标 inode 编号 |

为了保持 inode 为固定的 `128` 字节，当前实现做了两处紧凑存储：

- `link_cnt` 的低 16 位保存链接计数，高位保存 `rwx` 权限模式。
- `owner_name` 缓冲区中先保存 owner 字符串，再利用其结尾后的剩余空间保存 group 字符串。

#### `superBlock`

超级块保存根目录编号、用户表编号和空闲块栈。块分配与回收采用成组链接思路。

```cpp
typedef struct superBlock {
  int user_info_id;
  int root_dir_id;
  int stack_num;
  int stack[...];
} superBlock;
```

#### `dataBlock` 与 `indexBlock`

```cpp
typedef struct dataBlock {
  char content[BLOCK_SIZE];
} dataBlock;

typedef struct indexBlock {
  int data_block[BLOCK_SIZE / sizeof(int)];
} indexBlock;
```

两者大小均为一个块。`indexBlock` 用于保存二级索引指向的数据块编号。

#### `dirEntry`

目录本质上也是文件，其内容由目录项数组组成：

```cpp
typedef struct dirEntry {
  char file_name[MAX_NAME_LENGTH];
  int file_id;
} dirEntry;
```

目录项将文件名映射到 inode 编号。

#### `userEntry` 与 `groupEntry`

```cpp
typedef struct userEntry {
  char user_name[MAX_NAME_LENGTH];
  char user_passwd[MAX_PASSWD_LENGTH];
  char parent[MAX_NAME_LENGTH];
} userEntry;

typedef struct groupEntry {
  char group_name[MAX_NAME_LENGTH];
  char user_name[MAX_NAME_LENGTH];
} groupEntry;
```

`userEntry.parent` 用于表达树状用户关系。用户表和用户组表均保存在虚拟文件系统内部。

### 4.4 多级索引

`src/file.cpp` 中的内部函数 `getBlock()` 屏蔽了物理索引细节。上层只需要把文件视为按块编号访问的字节流。

```text
文件逻辑块 0 ... 10      -> inode.first_index[]
文件逻辑块 11 ... 1034  -> inode.second_index -> indexBlock.data_block[]
```

直接块区域最多容纳：

```text
11 * 4096 = 45056 字节
```

文件超过该长度后，系统自动分配二级索引块。可以通过 `stat file_name` 查看 `[second]` 和 `[second_data]`。

### 4.5 块分配、持久化与一致性

`AllocDataBlock()` 和 `ReleaseDataBlock()` 使用超级块中的空闲块栈管理空间。当栈需要扩展时，空闲块本身会保存下一组空闲块信息。

系统使用 `mmap()` 将虚拟磁盘映射到内存。修改 inode、块和超级块时会通过 `PutInode()`、`PutBlock()`、`PutSuperBlock()` 刷新到 `MyFileSystem`。

退出时 `CloseFileSystem()` 再次写回整个虚拟磁盘，因此下次启动选择 `N` 可以恢复原有数据。

### 4.6 文件权限与目录权限

权限模式采用类似 UNIX 的三组 `rwx` 位：

```text
owner | group | other
```

例如：

```text
640 = owner 可读写，group 可读，other 无权限
701 = owner 可读写执行，other 仅可执行
```

普通文件权限：

| 权限 | 含义 |
| --- | --- |
| `r` | 允许读取文件 |
| `w` | 允许写入文件 |
| `x` | 保留为执行权限位 |

目录权限：

| 权限 | 含义 |
| --- | --- |
| `r` | 允许使用 `dir` 列出目录内容 |
| `w` | 与 `x` 配合，允许增删或修改目录项 |
| `x` | 允许进入目录、穿越路径、按已知文件名查找文件 |

因此，一个权限为 `701` 的目录允许其他用户进入并访问已知文件名，但不允许列出目录内容或创建新文件。

`root` 用户绕过文件和目录权限检查。

## 5. 主要函数清单

### 5.1 命令解释器：`main.cpp`

| 函数 | 作用 |
| --- | --- |
| `main()` | 初始化共享信号量，打开或格式化文件系统，登录，循环解析命令，退出时保存 |
| `MainPage()` | 输出命令清单 |
| `CurrentDirector()` | 输出当前用户和当前路径提示符 |
| `print()` | 输出命令间分隔线 |

### 5.2 虚拟磁盘层：`src/disk.cpp`

| 函数 | 作用 |
| --- | --- |
| `FormatFileSystem()` | 清空并格式化虚拟磁盘，创建根目录、用户表、用户组表和默认用户 |
| `OpenFileSystem()` | 打开已有虚拟磁盘；磁盘尺寸异常时自动重新格式化 |
| `CloseFileSystem()` | 写回并关闭虚拟磁盘 |
| `GetSuperBlock()` | 获取超级块地址 |
| `GetInode()` | 按编号获取 inode |
| `GetBlock()` | 按编号获取数据块 |
| `GetIndexBlock()` | 将数据块解释为二级索引块 |
| `PutBlock()` | 将数据块刷新到磁盘文件 |
| `PutInode()` | 将 inode 刷新到磁盘文件 |
| `PutSuperBlock()` | 将超级块刷新到磁盘文件 |
| `AllocDataBlock()` | 从空闲块结构中分配一个编号 |
| `ReleaseDataBlock()` | 回收块编号 |
| `ShowDiskUsage()` | 输出块、inode 和最大文件长度统计，对应 `df/free` |

### 5.3 文件层：`src/file.cpp`

| 函数 | 作用 |
| --- | --- |
| `NewFile()` | 创建 inode 并初始化默认权限 |
| `Write()` | 按偏移写入字节流，必要时自动分配块 |
| `Append()` | 在文件末尾追加字节流 |
| `Read()` | 按偏移读取字节流，不会为读取操作分配新块 |
| `ReadEntry()` | 将文件视为定长记录数组并读取一项 |
| `WriteEntry()` | 将文件视为定长记录数组并写入一项 |
| `RemoveFile()` | 释放直接块、二级索引数据块并清空 inode |
| `GetLinkCount()` / `SetLinkCount()` | 读写 inode 中的链接计数 |
| `GetMode()` / `SetMode()` | 读写 inode 中的权限位 |
| `CanReadFile()` | 判断当前用户是否拥有文件读权限 |
| `CanWriteFile()` | 判断当前用户是否拥有文件写权限 |
| `CanExecuteFile()` | 判断当前用户是否拥有执行权限 |
| `getBlock()` | 内部函数：将文件逻辑块映射为直接块或二级索引块 |

### 5.4 目录与高级操作层：`src/directory.cpp`

| 函数 | 作用 |
| --- | --- |
| `CreateFile()` | 在目标目录中创建文件 |
| `Open()` | 解析路径并返回 inode 编号 |
| `OpenFile()` | 按 `r/w/rw/a` 模式打开文件 |
| `CloseFile()` | 关闭文件 |
| `DeleteFile()` | 删除文件或减少链接计数 |
| `CreateDir()` | 创建目录 |
| `DeleteDir()` | 递归删除目录及其内容 |
| `NextDir()` / `LastDir()` | 进入目标目录或返回上级目录 |
| `ReadDir()` / `ShowDir()` | 读取并展示目录项 |
| `GetPath()` | 生成当前绝对路径 |
| `Rename()` | 重命名文件或目录 |
| `Copy()` | 将文件复制到目标目录 |
| `Move()` | 将文件移动到目标目录 |
| `Link()` | 创建硬链接 |
| `Load()` | 从本地文件系统导入文件内容 |
| `ReadFile()` | 读取并输出整个文件 |
| `Chmod()` | 修改文件或目录权限 |
| `Chgrp()` | 修改文件或目录所属组 |
| `ShowStat()` | 输出 inode、权限、索引块和链接信息 |
| `resolve_path()` | 内部函数：解析绝对路径、相对路径、`.` 和 `..` |
| `resolve_parent()` | 内部函数：解析待创建目标的父目录和名称 |
| `require_dir_access()` | 内部函数：检查目录 `r/w/x` 权限 |

### 5.5 用户管理：`src/user.cpp`

| 函数 | 作用 |
| --- | --- |
| `LogIn()` | 校验用户名和密码并切换当前用户 |
| `Exist()` | 判断用户是否存在 |
| `GetCurrentUser()` | 返回当前用户 |
| `Validate()` | 根据树状用户关系判断管理权限 |
| `UserAdd()` | 新增用户，父用户为当前操作者 |
| `UserDel()` | 删除用户，并重新连接其子用户的父级关系 |
| `ShowUsers()` | 输出用户列表 |
| `GroupAdd()` | 新增用户组 |
| `UserModGroup()` | 将用户加入指定组 |
| `UserInGroup()` | 判断用户是否属于指定组 |
| `ShowGroups()` | 输出用户组及其成员 |
| `GetOwnerName()` | 获取 inode 所有者 |
| `GetGroupName()` | 获取 inode 所属组 |
| `SetGroupName()` | 修改 inode 所属组 |

## 6. 命令手册

### 6.1 文件与目录

| 命令 | 说明 |
| --- | --- |
| `create file_name [content...]` | 创建文件；可在同一行写入初始内容 |
| `open file_name [r\|w\|rw\|a]` | 打开文件；默认模式为 `rw` |
| `close file_name` | 关闭文件 |
| `read file_name` | 读取已打开的文件 |
| `write file_name pos content` | 从非负偏移 `pos` 写入内容 |
| `append file_name content` | 在已打开文件尾部追加内容 |
| `delfile file_name` | 删除文件 |
| `delete file_name` | `delfile` 的别名 |
| `unlink file_name` | 删除一个链接名称；底层调用文件删除逻辑 |
| `mkdir dir_name` | 创建目录 |
| `deldir dir_name` | 递归删除目录 |
| `cd dir_name` | 改变当前目录，支持绝对路径、相对路径、`.` 和 `..` |
| `dir` | 列出当前目录内容 |
| `rename old_name new_name` | 重命名文件或目录 |
| `copy file_name dst_dir` | 复制文件到目标目录 |
| `move file_name dst_dir` | 移动文件到目标目录 |
| `link src_file dst_file` | 创建硬链接 |
| `load local_file dst_file` | 将本地文件内容追加导入到已创建且已打开的目标文件 |

注意：

- `create` 的初始内容允许包含空格。
- `write` 和 `append` 的交互参数目前按一个单词读取，不适合直接写入包含空格的文本。
- `copy`、`move` 和 `link` 面向普通文件或链接文件，不用于复制整个目录树。

### 6.2 权限、用户与用户组

| 命令 | 说明 |
| --- | --- |
| `chmod mode file_name` | 修改权限，例如 `chmod 640 report` |
| `chgrp group file_name` | 修改文件所属组 |
| `useradd user_name passwd` | 新增用户，父用户为当前用户 |
| `userdel user_name` | 删除用户 |
| `users` | 列出用户 |
| `login user_name` | 切换用户，随后输入密码 |
| `groupadd group_name` | 新增用户组 |
| `usermod user_name group_name` | 将用户加入用户组 |
| `groups` | 列出用户组及成员 |

### 6.3 系统与展示

| 命令 | 说明 |
| --- | --- |
| `format` | 重新格式化文件卷并切换回 `root` |
| `stat file_name` | 展示 inode、owner、group、mode、size、link、直接块和二级索引 |
| `df` | 展示块和 inode 使用情况 |
| `free` | `df` 的同义命令 |
| `log` | 开关底层块读写日志 |
| `clear` | 清空终端 |
| `help` | 展示命令清单 |
| `logout` | 退出系统并保存虚拟磁盘 |

## 7. 典型运行流程

### 7.1 基础文件操作

```text
mkdir /project
mkdir /project/src
cd /project/src
create readme hello world
open readme rw
read readme
write readme 0 OS
append readme plus
read readme
stat readme
close readme
```

### 7.2 复制、移动与硬链接

```text
mkdir /archive
create /project/note data
open /project/note rw
copy /project/note /archive
rename /archive/note /archive/note_copy
move /archive/note_copy /project
link /project/note_copy /project/note_link
open /project/note_link r
read /project/note_link
stat /project/note_link
unlink /project/note_copy
read /project/note_link
unlink /project/note_link
```

删除 `/project/note_copy` 后，链接计数仍大于零，因此 `/project/note_link` 仍然可以访问内容。最后一个链接被删除后，文件块才会回收。

### 7.3 用户组与文件权限

```text
create /teamdata group_content
groupadd dev
usermod usr1 dev
chgrp dev /teamdata
chmod 640 /teamdata
groups
login usr1
usr1
open /teamdata r
read /teamdata
```

`usr1` 属于 `dev` 组，因此可以读取权限为 `640` 的文件，但不能写入。

### 7.4 目录 `r/w/x` 权限

```text
mkdir /secure
create /secure/known visible
chmod 604 /secure/known
chmod 701 /secure
login usr1
usr1
cd /secure
dir
open known r
read known
create denied nope
```

预期结果：

- `cd /secure` 成功，因为其他用户拥有目录 `x` 权限。
- `dir` 失败，因为其他用户没有目录 `r` 权限。
- `read known` 成功，因为路径可穿越且文件本身允许读取。
- `create denied nope` 失败，因为其他用户没有目录 `w` 权限。

### 7.5 本地导入与二级索引

先在本地终端创建一个超过直接块区域的文件：

```bash
perl -e 'print "A" x 49152' > /tmp/large_import.txt
```

然后进入文件系统：

```text
create /big
open /big rw
load /tmp/large_import.txt /big
stat /big
df
```

因为 `49152 > 11 * 4096`，`stat` 应输出非零的 `[second]` 和 `[second_data]`。

### 7.6 持久化

第一次启动选择 `Y`：

```text
mkdir /persist
create /persist/note saved
logout
```

第二次启动选择 `N`：

```text
open /persist/note r
read /persist/note
```

应能读取到：

```text
saved
```

## 8. 测试覆盖

全量测试入口：

```bash
./scripts/run_all_tests.sh
```

主要测试脚本：

| 脚本 | 覆盖内容 |
| --- | --- |
| `test_smoke.sh` | 登录、目录、文件创建、读写、关闭 |
| `test_format.sh` | 运行期格式化 |
| `test_default_users.sh` | 默认用户 |
| `test_paths.sh` | 绝对路径、相对路径、多级路径 |
| `test_open_semantics.sh` | 打开与关闭语义 |
| `test_open_modes.sh` | `r/w/rw` 模式 |
| `test_create_with_content.sh` | 创建时一次性写入 |
| `test_unlink.sh` | 链接计数与解绑 |
| `test_permissions.sh` | 文件权限 |
| `test_directory_permissions.sh` | 目录 `r/w/x` 权限 |
| `test_directory_mutation_permissions.sh` | 目录写权限对增删改操作的约束 |
| `test_groups.sh` | 用户组、`chgrp` 和组权限 |
| `test_stat_df.sh` | `stat`、`df/free` 和二级索引展示 |
| `test_stat_variants.sh` | `stat` 对目录与链接文件的展示 |
| `test_load_large_index.sh` | 本地导入与二级索引 |
| `test_persistence.sh` | 保存和重新打开虚拟磁盘 |
| `test_recursive_delete_df.sh` | 递归删除和空间回收 |
| `test_edges.sh` | 重复创建、非法偏移、缺失文件等边界情况 |
| `test_misc_commands.sh` | `help/log/clear/append/useradd/userdel/delfile` |
| `test_link_copy_move.sh` | 链接、复制、移动组合流程 |

## 9. 当前实现边界

当前版本适合课程设计演示和功能验证，仍有一些可以继续优化的方向：

- inode 与数据块共用编号，结构简单但会损失一部分空间利用率。
- 文件只实现直接索引加一层二级索引，没有继续扩展三级索引。
- 目录使用父目录编号表达 `..`，没有在目录文件中显式保存 `.` 与 `..` 目录项。
- 普通文件的执行权限位可保存和展示，但没有实现可执行文件加载。
- 打开文件表保存在进程运行时内存中，重启后不会保留打开状态。
- `write` 和 `append` 命令的文本参数按单词解析。
- 采用随写随刷策略，易于保证演示中的一致性，但性能不是主要目标。
- 进程间同步采用较粗粒度的信号量锁。

以上边界不影响 PPT 要求中的核心文件系统功能和当前验收演示流程。
