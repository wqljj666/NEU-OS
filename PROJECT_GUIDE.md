# NEU-OS 文件系统 v3 设计与使用说明

## 1. 项目简介

本项目使用 C++17 在 Linux 环境中模拟一个多用户、多级目录文件系统。程序使用本地文件 `MyFileSystem` 作为虚拟磁盘，在其上组织超级块、inode 区和数据块区，并提供接近命令行文件系统的交互方式。

项目在基础文件操作之外，还实现了多级路径、持久化、硬链接、复制与移动、混合索引、用户组、密码修改、文件权限、目录权限、空间统计和 inode 信息展示等功能。

v3 在保留简单磁盘结构体的同时，引入少量职责明确的类：`VirtualDisk`、`VolumeManager`、`InodeAllocator`、`BlockAllocator`、`BlockMapper`、`FileStore`、`FileService`、`DirectoryStore`、`PathResolver`、`AccessControl`、`Session`、`UserManager`、`FileSystem` 和 `CommandShell`。设计重点是加强内聚、降低耦合，不追求复杂类层次。

## 2. 快速开始

### 2.1 编译

在项目根目录执行：

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v3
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
./scripts/run_stage0_tests.sh
```

测试脚本和 C++ 测试都会在独立临时目录中运行，不会污染项目根目录下用于手动演示的 `MyFileSystem`。

严格警告构建：

```bash
cmake -S . -B build-strict -G "Unix Makefiles" \
  -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror"
cmake --build build-strict
ctest --test-dir build-strict --output-on-failure
```

AddressSanitizer 与 UndefinedBehaviorSanitizer 构建：

```bash
cmake -S . -B build-sanitize -G "Unix Makefiles" \
  -DBUILD_TESTING=ON \
  -DENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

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

脚本会在独立临时目录中创建用于演示的文件卷和本地导入文件，不会覆盖项目根目录中的 `MyFileSystem`。演示覆盖初始化、路径、文件 IO、打开模式、链接、复制、移动、大文件导入、混合索引、空间统计、用户组、文件权限、目录权限、递归删除和退出保存。

## 3. 目录结构

```text
NEU-OS-filesystem_v3/
├── CMakeLists.txt                 # CMake 构建配置
├── main.cpp                       # 初始化、登录、运行 shell、关闭资源
├── include/
│   ├── fs_types.h                 # 磁盘 POD 结构和常量
│   ├── virtual_disk.h             # VirtualDisk 虚拟磁盘对象
│   ├── volume_manager.h           # VolumeManager 文件卷生命周期对象
│   ├── inode_allocator.h          # InodeAllocator inode 位图分配器
│   ├── block_allocator.h          # BlockAllocator 数据块分配器
│   ├── block_mapper.h             # BlockMapper 文件逻辑块映射对象
│   ├── file_store.h               # FileStore 原始文件存储对象
│   ├── file_service.h             # FileService 用户态文件 IO 对象
│   ├── directory_store.h          # DirectoryStore 目录项存储对象
│   ├── path_resolver.h            # PathResolver 路径解析对象
│   ├── access_control.h           # AccessControl 访问控制对象
│   ├── session.h                  # Session 运行时会话对象
│   ├── filesystem.h               # FileSystem 命令层外观
│   ├── user_manager.h             # UserManager 用户管理入口
│   ├── command_shell.h            # CommandShell 整行命令解释器
│   ├── logging.h                  # 日志开关声明和 LOG 宏
│   ├── user_compat.h              # 旧用户自由函数窄兼容声明
│   ├── head.h                     # 面向旧测试的自由函数聚合入口
│   └── print.h                    # 终端颜色输出
├── src/
│   ├── disk.cpp                   # VirtualDisk 命令级锁、映射、地址访问和刷新
│   ├── volume_manager.cpp         # 文件卷挂载、格式化、重建和系统初始化
│   ├── inode_allocator.cpp        # inode 位图分配、释放和统计
│   ├── block_allocator.cpp        # 数据块成组链接分配、释放和统计
│   ├── block_mapper.cpp           # 直接、一级/二级/三级间接索引映射和块回收
│   ├── file.cpp                   # FileStore inode 生命周期和原始字节流 IO
│   ├── file_service.cpp           # 权限、打开模式和用户态读写追加语义
│   ├── directory_store.cpp        # 定长目录项读写、复用和尾部压缩
│   ├── path_resolver.cpp          # 绝对/相对路径、.、..、当前路径
│   ├── access_control.cpp         # owner/group/other 与目录权限判断
│   ├── session.cpp                # 当前目录、当前用户、打开文件表
│   ├── filesystem.cpp             # FileSystem 路径入口、会话 IO、浏览和元数据
│   ├── filesystem_namespace.cpp   # FileSystem 创建、删除、链接、复制和移动
│   ├── user_manager.cpp           # 用户管理外观方法
│   ├── command_shell.cpp          # 整行命令解析和分发
│   ├── directory.cpp              # 旧目录自由函数兼容转发
│   └── user.cpp                   # 登录、用户、用户组、所有者信息
├── scripts/
│   ├── run_all_tests.sh           # 全量黑盒测试入口
│   ├── demo_acceptance.sh         # 验收展示脚本
│   └── test_*.sh                  # 各功能专项测试
└── test/
    ├── test_alloc.cpp             # 底层块分配测试
    ├── test_inode_alloc.cpp       # inode 与数据块独立分配测试
    ├── test_volume_init.cpp       # 文件卷格式化初始化顺序测试
    ├── test_compat_api.cpp        # 旧自由函数 API 兼容测试
    ├── test_link.cpp              # 链接相关测试
    ├── test_maxdisk.cpp           # 磁盘容量测试
    ├── test_maxlength.cpp         # 文件长度测试
    └── test_sparse_read.cpp       # 稀疏文件读取测试
```

程序运行后会生成以下文件：

| 文件 | 作用 |
| --- | --- |
| `MyFileSystem` | 虚拟磁盘文件，保存文件系统数据 |
| `test-logs/` | 黑盒测试和演示脚本生成的日志 |

这些运行时文件已经加入 `.gitignore`。

## 4. 总体设计

### 4.1 分层结构

系统由以下聚焦模块分层协作：

| 层次 | 文件 | 主要职责 |
| --- | --- | --- |
| 命令解释层 | `CommandShell` | 整行解析用户输入，通过外观对象调用功能 |
| 业务外观层 | `FileSystem` / `UserManager` | 组合下层模块实现用例，为命令层提供窄接口 |
| 路径与目录项层 | `PathResolver` / `DirectoryStore` | 路径穿越、当前路径生成、目录项查找、插入、复用和尾部压缩 |
| 访问控制层 | `AccessControl` | 集中判断 root、owner、group、other 和文件/目录 `rwx` 权限 |
| 目录与高级操作层 | `src/filesystem.cpp` / `src/filesystem_namespace.cpp` | 目录操作、链接、复制、移动、导入、`stat` |
| 兼容入口层 | `head.h` / `src/directory.cpp` 等 | 聚合旧自由函数签名，并转发给所属模块 |
| 用户态文件 IO 层 | `FileService` | 文件权限、打开状态、打开模式和用户态读写追加 |
| 文件存储层 | `FileStore` | inode 生命周期、原始字节 IO 和截断 |
| 块映射层 | `BlockMapper` | 直接块、一级/二级/三级间接索引映射和文件占用块回收 |
| 文件卷管理层 | `VolumeManager` | 挂载、格式化、旧格式重建、系统元数据初始化、`df/free` |
| 资源分配层 | `InodeAllocator` / `BlockAllocator` | inode 位图和数据块成组链接空闲栈的分配、回收与统计 |
| 虚拟磁盘层 | `VirtualDisk` | 命令级全局锁、文件描述符、`mmap()` 生命周期、物理地址访问和刷新 |

`Session` 独立保存当前目录、当前用户和打开文件表。磁盘结构继续使用 POD，不为序列化结构机械增加类包装。生产源码通过聚焦头文件协作，不再包含 `head.h`；该文件只为旧测试和外部兼容调用聚合自由函数声明。

核心文件数据链条如下：

```text
CommandShell
    |
    v
FileSystem ---------> UserManager
    |
    v
FileService --------> AccessControl + Session
    |
    v
FileStore ----------> InodeAllocator
    |                     |
    +---------------------+------> VirtualDisk
    |
    v
BlockMapper --------> BlockAllocator
                           |
                           v
                      VirtualDisk
```

路径和目录树操作由 `FileSystem` 组合 `PathResolver` 与 `DirectoryStore` 完成。文件卷生命周期由 `VolumeManager` 统一编排，它在格式化时组合 `VirtualDisk`、两个分配器、`FileStore`、`Session` 与 `UserManager`。

### 4.2 文件卷组织

主要常量定义在 `include/fs_types.h`：

| 常量 | 值 | 说明 |
| --- | --- | --- |
| `BLOCK_SIZE` | `4096` 字节 | 数据块大小 |
| `INODE_SIZE` | `128` 字节 | inode 大小 |
| `DISK_SIZE` | 约 `50MB` | 虚拟磁盘大小 |
| `MAX_BLOCK_NUMBER` | `12412` | 数据块槽位数，编号范围为 `0 ... 12411` |
| `MAX_INODE_NUMBER` | `12412` | inode 槽位数，编号范围为 `0 ... 12411` |
| `INODE_ADDRESS_COUNT` | `10` | inode 中的地址槽数量 |
| `DIRECT_INDEX_COUNT` | `7` | 直接块地址槽数量 |
| `INDEX_BLOCK_POINTERS` | `1024` | 一个索引块可保存的块号数量 |
| `MAX_FILE_SIZE` | `50765824` 字节 | 单文件最大长度，已扣除索引块和基础系统块开销 |
| `FS_FORMAT_VERSION` | `4` | 当前文件卷格式版本 |

虚拟磁盘布局如下：

```text
+----------------------+-------------------------+-------------------------+
| superBlock           | inode 区                | dataBlock 区             |
| 1 个 BLOCK_SIZE      | MAX_BLOCK_NUMBER 项     | MAX_BLOCK_NUMBER 项      |
+----------------------+-------------------------+-------------------------+
```

inode 与数据块使用独立分配器。inode 由超级块中的位图管理，数据块由成组链接空闲栈管理。创建空文件时只分配 inode，首次写入时才按需分配数据块。

编号 `0` 作为“未分配”标记保留，实际可分配的 inode 和数据块从 `1` 开始。

#### 4.2.1 格式化与挂载顺序

`VolumeManager` 负责文件卷生命周期。格式化顺序固定为：

```text
创建并映射空卷
  -> 写入超级块格式信息
  -> 初始化 inode 位图和数据块空闲栈
  -> 创建根目录、用户表和用户组表 inode
  -> 重置 Session
  -> 写入 root、usr1 ... usr8 和 root 用户组
  -> 写回完整文件卷
```

打开已有文件卷时，`VirtualDisk::mount()` 检查文件尺寸并映射虚拟磁盘，`VolumeManager::open()` 再检查 magic、格式版本和布局参数。尺寸或格式不兼容时，系统会自动重新格式化。

### 4.3 核心结构体

#### `inode`

inode 保存文件类型、编号、长度、链接计数、权限、所有者和数据块索引。

```cpp
struct inode {
  file_type type;
  int id;
  int length;
  int link_count;
  int mode;
  int parent_inode;
  char owner_name[MAX_NAME_LENGTH];
  char group_name[MAX_NAME_LENGTH];
  int address[INODE_ADDRESS_COUNT];
};
```

| 字段 | 使用场景 |
| --- | --- |
| `parent_inode` | 目录的父目录 inode 编号 |
| `address[0..6]` | 直接数据块 |
| `address[7]` | 一级间接索引块 |
| `address[8]` | 二级间接索引块 |
| `address[9]` | 三级间接索引块 |

inode 保持固定 `128` 字节，同时显式保存链接计数、权限、owner 和 group。文件名只保存在目录项中；硬链接由多个目录项引用同一个 inode 表达。

#### `superBlock`

超级块保存格式标识、格式版本、布局参数、关键元数据 inode 编号、inode 位图和空闲数据块栈。数据块分配与回收采用成组链接思路。

```cpp
struct superBlock {
  int magic;
  int version;
  int block_size;
  int inode_size;
  int max_block_number;
  int max_inode_number;
  int root_dir_id;
  int user_info_id;
  int group_info_id;
  int stack_num;
  unsigned char inode_bitmap[...];
  int stack[...];
};
```

#### `dataBlock` 与 `indexBlock`

```cpp
struct dataBlock {
  char content[BLOCK_SIZE];
};

struct indexBlock {
  int data_block[BLOCK_SIZE / sizeof(int)];
};
```

两者大小均为一个块。`indexBlock` 可保存数据块编号，也可保存下一级索引块编号。

#### `dirEntry`

目录本质上也是文件，其内容由目录项数组组成：

```cpp
struct dirEntry {
  char file_name[MAX_NAME_LENGTH];
  int file_id;
};
```

目录项将文件名映射到 inode 编号。

#### `userEntry` 与 `groupEntry`

```cpp
struct userEntry {
  char user_name[MAX_NAME_LENGTH];
  char user_passwd[MAX_PASSWD_LENGTH];
  char parent[MAX_NAME_LENGTH];
};

struct groupEntry {
  char group_name[MAX_NAME_LENGTH];
  char user_name[MAX_NAME_LENGTH];
};
```

`userEntry.parent` 用于表达树状用户关系。用户表和用户组表均保存在虚拟文件系统内部。

### 4.4 多级索引

`BlockMapper::get()` 屏蔽了物理索引细节。上层只需要把文件视为按块编号访问的字节流。

```text
逻辑块 0 ... 6
  -> inode.address[0..6]                         直接索引

逻辑块 7 ... 1030
  -> inode.address[7] -> indexBlock              一级间接索引

逻辑块 1031 ...
  -> inode.address[8] -> indexBlock -> indexBlock
                                                 二级间接索引

更大文件
  -> inode.address[9] -> indexBlock -> indexBlock -> indexBlock
                                                 三级间接索引
```

直接块区域最多容纳：

```text
7 * 4096 = 28672 字节
```

文件超过直接块区域后，系统自动按需分配一级间接索引块；超过一级间接范围后，继续分配二级间接索引块。当前虚拟磁盘约 `50MB`，实际最大文件会落在二级间接范围内，三级间接地址槽已经实现但通常不会被该容量触发。可以通过 `stat file_name` 查看 `[single]`、`[double]`、`[triple]` 以及对应数据块列表。

### 4.5 块分配、持久化与一致性

`InodeAllocator` 使用超级块中的 inode 位图管理索引节点。`BlockAllocator` 使用超级块中的空闲块栈管理数据空间；当栈需要扩展时，空闲块本身会保存下一组空闲块信息。旧入口 `AllocInode()`、`ReleaseInode()`、`AllocDataBlock()` 和 `ReleaseDataBlock()` 继续保留，但只负责转发。

系统使用 `mmap()` 将虚拟磁盘映射到内存。修改 inode、块和超级块时会调用 `VirtualDisk::flushInode()`、`flushBlock()` 和 `flushSuperBlock()` 刷新到 `MyFileSystem`。旧入口 `PutInode()`、`PutBlock()` 和 `PutSuperBlock()` 同样只做兼容转发。

退出时 `VolumeManager::close()` 再次写回整个虚拟磁盘，因此下次启动选择 `N` 可以恢复原有数据。兼容入口 `CloseFileSystem()` 委托该方法。

系统支持简单多终端交互。多个进程可以同时挂载同一个虚拟文件卷，但 `CommandShell` 在执行每一条命令前会通过 `VirtualDisk::lockCommand()` 获取 `flock()` 排他锁，命令结束后刷新文件卷并释放锁。这样多个终端可以串行协同操作同一文件卷，同时避免两个命令并发修改超级块、inode、目录项或数据块。

该模型仍是“命令级串行协同”，不是完整并行文件系统。每个终端拥有独立 `Session`，包括当前用户、当前目录和打开文件表；如果一个终端删除另一个终端已打开的文件，仍按当前课程设计语义处理，不模拟完整 POSIX 延迟删除。

目录文件不额外写入 `.` 与 `..` 特殊目录项。路径解析器将 `.` 解释为当前目录，将 `..` 解释为 inode 中的 `parent_inode`。这可以保留常见路径语义，同时避免列目录、递归删除和链接计数中的特殊分支。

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

权限判断集中在 `AccessControl`。该对象只回答“是否允许”，不负责输出错误、不解析路径，也不修改 inode；命令函数根据判断结果决定提示和后续操作。

### 4.7 会话与打开模式

`Session` 保存当前目录、当前用户和运行时打开文件表。打开文件表以 inode 编号为键，因此两个硬链接名称引用同一 inode 时会共享打开状态。

`open` 支持以下模式：

| 模式 | 含义 |
| --- | --- |
| `r` | 允许读取 |
| `w` | 允许写入 |
| `rw` | 允许读取和写入，默认模式 |
| `a` | 以可写方式打开；追加位置由 `append` 命令决定 |

面向用户的 `FileService` 同时检查权限位、是否打开和打开模式。复制文件、创建初始内容、目录项读写等内部操作使用 `FileStore::rawRead()` 与 `rawWrite()`，不会被用户态打开表阻断。

## 5. 主要函数清单

### 5.1 程序入口与命令解释器

| 函数 | 作用 |
| --- | --- |
| `main()` | 打开或格式化文件系统，登录，运行 shell，退出时保存 |
| `CommandShell::run()` | 整行读取命令，校验会话状态并调用分发逻辑 |
| `CommandShell::executeLine()` | 解析一行命令并调用 `FileSystem` 或 `UserManager` |
| `CommandShell::showHelp()` | 输出命令清单 |

### 5.2 文件卷、分配器与虚拟磁盘

| 模块与函数 | 作用 |
| --- | --- |
| `VolumeManager::format()` | 清空并格式化虚拟磁盘，创建根目录、用户表、用户组表和默认用户 |
| `VolumeManager::open()` | 打开已有虚拟磁盘；尺寸或格式版本不兼容时提示并重新格式化 |
| `VolumeManager::close()` | 写回并关闭虚拟磁盘 |
| `VolumeManager::showUsage()` | 输出块、inode 和最大文件长度统计，对应 `df/free` |
| `InodeAllocator::initialize()` / `allocate()` / `release()` | 初始化 inode 位图，分配或回收编号 |
| `InodeAllocator::countUsed()` | 统计已使用 inode 数量 |
| `BlockAllocator::initialize()` / `allocate()` / `release()` | 初始化成组链接空闲栈，分配或回收数据块 |
| `BlockAllocator::countFree()` | 遍历成组链接结构，统计剩余数据块 |
| `VirtualDisk::create()` / `mount()` | 创建空卷或挂载已有磁盘文件 |
| `VirtualDisk::lockCommand()` / `unlockCommand()` | 为单条命令获取或释放文件卷全局锁 |
| `VirtualDisk::close()` | 写回映射内容并关闭虚拟磁盘 |
| `VirtualDisk::flushBlock()` / `flushInode()` / `flushSuperBlock()` | 刷新数据块、inode 或超级块 |
| `VirtualDisk::flushAll()` | 写回完整文件卷 |
| `VirtualDisk::superBlockAt()` / `inodeAt()` / `blockAt()` / `indexBlockAt()` | 获取磁盘结构的物理地址 |
| `VirtualDisk::toggleLog()` | 切换底层读写日志开关 |

旧自由函数入口继续保留，便于旧测试和渐进迁移：

| 兼容函数 | 作用 |
| --- | --- |
| `OpenFileSystem()` / `FormatFileSystem()` / `CloseFileSystem()` | 委托 `VolumeManager` 管理文件卷 |
| `ShowDiskUsage()` | 委托 `VolumeManager` 输出 `df/free` 统计 |
| `AllocInode()` / `ReleaseInode()` | 委托 `InodeAllocator` |
| `AllocDataBlock()` / `ReleaseDataBlock()` | 委托 `BlockAllocator` |
| `GetSuperBlock()` / `GetInode()` / `GetBlock()` / `GetIndexBlock()` | 委托 `VirtualDisk` 获取物理地址 |
| `PutSuperBlock()` / `PutInode()` / `PutBlock()` | 委托 `VirtualDisk` 刷新数据 |

### 5.3 文件层：`BlockMapper`、`FileStore` 与 `FileService`

| 模块与函数 | 作用 |
| --- | --- |
| `BlockMapper::get()` | 将文件逻辑块映射为直接块或间接索引块，按需分配 |
| `BlockMapper::releaseFrom()` | 回收指定逻辑块之后的数据块，必要时回收空索引块 |
| `BlockMapper::releaseAll()` | 回收 inode 占用的全部数据块 |
| `FileStore::create()` | 创建 inode 并初始化默认权限 |
| `FileStore::remove()` | 通过 `BlockMapper` 释放文件占用块并清空 inode |
| `FileStore::truncate()` | 将文件收缩到指定长度，并释放不再使用的尾部数据块 |
| `FileStore::rawWrite()` | 内部原始写入，不依赖用户态打开文件表 |
| `FileStore::rawRead()` | 内部原始读取；稀疏文件未分配区间按零字节读取 |
| `FileService::write()` / `append()` | 检查权限、打开状态和写模式后委托 `FileStore` |
| `FileService::read()` | 检查权限、打开状态和读模式后委托 `FileStore` |
| `FileService::readEntry()` / `writeEntry()` | 将文件视为定长记录数组，供用户表和用户组表使用 |

旧自由函数入口继续保留：`NewFile()`、`RemoveFile()`、`RawRead()` 和 `RawWrite()` 委托 `FileStore`；`Read()`、`Write()`、`Append()`、`ReadEntry()` 和 `WriteEntry()` 委托 `FileService`。`GetLinkCount()`、`SetLinkCount()`、`GetMode()`、`SetMode()` 和 `CanReadFile()` 等元数据兼容函数也继续可用。

### 5.4 目录项存储与路径解析

`DirectoryStore` 只处理目录文件中的定长记录，不读取登录态，也不判断用户权限。目录项尾部压缩需要释放块时，它通过 `FileStore::truncate()` 完成，不直接理解块索引布局。

| 函数 | 作用 |
| --- | --- |
| `DirectoryStore::read()` | 读取一个目录项 |
| `DirectoryStore::find()` | 按名称查找 inode 和目录项位置 |
| `DirectoryStore::entryCount()` | 返回目录文件中的目录项数量 |
| `DirectoryStore::nameForInode()` | 根据 inode 编号反查目录项名称 |
| `DirectoryStore::makeEntry()` | 构造定长目录项 |
| `DirectoryStore::write()` | 覆盖指定目录项 |
| `DirectoryStore::insert()` | 优先复用空槽，必要时在目录尾部追加 |
| `DirectoryStore::clear()` | 清空目录项，并压缩连续空白尾部 |
| `PathResolver::resolve()` | 解析绝对路径、相对路径、`.` 和 `..` |
| `PathResolver::resolveParent()` | 解析待创建目标的父目录和名称 |
| `PathResolver::parentOf()` | 获取目录父 inode；根目录的父级仍视为根目录 |
| `PathResolver::currentPath()` | 根据目录父链生成当前绝对路径 |
| `PathResolver::isAncestorOrSelf()` | 判断目录祖先关系，避免移动成环或删除当前路径 |

### 5.5 访问控制：`AccessControl`

| 函数 | 作用 |
| --- | --- |
| `AccessControl::canAccess()` | 根据 root、owner、group、other 和权限位判断访问 |
| `AccessControl::canRead()` / `canWrite()` / `canExecute()` | 判断单项 `r/w/x` 权限 |
| `AccessControl::canAccessDirectory()` | 判断目标是目录且拥有指定目录权限 |
| `AccessControl::canManage()` | 根据树状用户关系判断当前用户是否可管理 inode |
| `AccessControl::canChangeMode()` | 判断当前用户是否可以修改权限位 |
| `AccessControl::canChangeGroup()` | 判断当前用户是否可以修改所属组 |

### 5.6 目录与高级操作层：`FileSystem`

`FileSystem` 组合 `PathResolver`、`DirectoryStore`、`FileStore`、`FileService`、`AccessControl`、`Session`、`UserManager`、`VolumeManager` 和 `VirtualDisk` 完成用户可见的文件系统用例。实现按职责拆为两个源码文件：`filesystem.cpp` 保存路径入口、会话 IO、目录浏览和元数据操作；`filesystem_namespace.cpp` 保存会改变目录树结构的操作。

| 函数 | 作用 |
| --- | --- |
| `FileSystem::createFile()` / `createDirectory()` | 在目标目录中创建文件或目录 |
| `FileSystem::deleteFile()` / `deleteDirectory()` | 删除文件、减少链接计数或递归删除目录 |
| `FileSystem::inodeForPath()` | 解析路径并返回 inode 编号 |
| `FileSystem::openFile()` / `closeFile()` | 按 `r/w/rw/a` 模式打开或关闭文件 |
| `FileSystem::appendFile()` / `writeFile()` / `readFile()` | 面向命令层的文件 IO |
| `FileSystem::changeDirectory()` / `listDirectory()` | 切换目录或展示目录项 |
| `FileSystem::rename()` / `copy()` / `move()` | 重命名、复制或移动 |
| `FileSystem::link()` | 创建硬链接 |
| `FileSystem::load()` | 从本地文件系统导入文件内容 |
| `FileSystem::chmod()` / `chgrp()` | 修改权限或所属组 |
| `FileSystem::stat()` | 输出 inode、权限、索引块和链接信息 |
| `FileSystem::showDiskUsage()` | 委托 `VolumeManager` 输出 `df/free` |

`src/directory.cpp` 仅保留 `CreateFile()`、`Open()`、`DeleteFile()`、`Rename()` 等旧自由函数，并将调用直接转发给 `FileSystem`。这样旧 C++ 测试仍然有效，同时业务实现只有一个归属位置。

### 5.7 用户管理：`UserManager` 与 `src/user.cpp`

`UserManager` 是命令层与访问控制层使用的窄外观。`src/user.cpp` 保留用户表、用户组表和树状父子关系的具体实现，并通过 `user_compat.h` 暴露兼容自由函数。

| 函数 | 作用 |
| --- | --- |
| `UserManager::login()` / `exists()` / `currentUser()` | 登录、检查用户是否存在、获取当前用户 |
| `UserManager::addUser()` / `deleteUser()` / `changePassword()` / `showUsers()` | 管理用户 |
| `UserManager::addGroup()` / `addUserToGroup()` / `showGroups()` | 管理用户组 |
| `UserManager::canManage()` / `inGroup()` | 为访问控制提供树状管理关系和组成员判断 |
| `LogIn()` | 校验用户名和密码并切换当前用户 |
| `Exist()` | 判断用户是否存在 |
| `GetCurrentUser()` | 返回当前用户 |
| `Validate()` | 根据树状用户关系判断管理权限 |
| `UserAdd()` | 新增用户，父用户为当前操作者 |
| `UserDel()` | 删除用户，并重新连接其子用户的父级关系 |
| `UserPasswd()` | 修改用户密码；root 可修改任意用户，普通用户只能修改自己 |
| `ShowUsers()` | 输出用户列表 |
| `GroupAdd()` | 新增用户组 |
| `UserModGroup()` | 将用户加入指定组 |
| `UserInGroup()` | 判断用户是否属于指定组 |
| `ShowGroups()` | 输出用户组及其成员 |
| `GetOwnerName()` | 获取 inode 所有者 |
| `GetGroupName()` | 获取 inode 所属组 |
| `SetGroupName()` | 修改 inode 所属组 |

### 5.8 会话与兼容入口

| 模块与函数 | 作用 |
| --- | --- |
| `Session::reset()` | 重置当前目录和打开文件表，并打开内部用户表 |
| `Session::openFile()` / `closeFile()` | 维护 inode 到打开模式的映射 |
| `Session::isOpen()` / `canRead()` / `canWrite()` | 查询运行时打开状态 |
| `Session::currentUser()` / `setCurrentUser()` | 读取或切换当前用户 |
| `head.h` | 聚合旧自由函数声明，仅供旧测试和外部兼容调用 |
| `logging.h` | 提供日志开关声明和 `LOG` 宏 |
| `user_compat.h` | 为旧用户自由函数提供窄声明边界 |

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
| `tree [dir_name]` | 递归显示当前目录或指定目录的文件树 |
| `rename old_name new_name` | 重命名文件或目录 |
| `copy file_name dst_dir` | 复制文件到目标目录 |
| `move file_name dst_dir` | 移动文件到目标目录 |
| `link src_file dst_file` | 创建硬链接 |
| `load local_file dst_file` | 将本地文件内容追加导入到已创建且已打开的目标文件 |

注意：

- `create` 的初始内容允许包含空格。
- `create`、`write` 和 `append` 都会保留固定参数之后的文本，可直接写入包含空格的内容。
- `create` 不会自动打开文件；后续用户态读写前仍需执行 `open`。
- 同一 inode 重复执行 `open` 不会覆盖已有打开模式，应先 `close` 再以新模式打开。
- `load` 将本地文件内容追加到目标文件末尾，不会先清空目标文件。
- `copy`、`move` 和 `link` 面向普通文件或硬链接名称，不用于复制或移动整个目录树。
- `rename` 可用于普通文件和目录；跨目录重命名目录时会同步更新父目录编号，并拒绝形成目录环。

### 6.2 权限、用户与用户组

| 命令 | 说明 |
| --- | --- |
| `chmod mode file_name` | 修改权限，例如 `chmod 640 report` |
| `chgrp group file_name` | 修改文件所属组 |
| `useradd user_name passwd` | 新增用户，父用户为当前用户 |
| `userdel user_name` | 删除用户 |
| `passwd [user_name] passwd` | 修改密码；省略 `user_name` 时修改当前用户密码 |
| `users` | 列出用户 |
| `login user_name` | 切换用户，随后输入密码 |
| `groupadd group_name` | 新增用户组 |
| `usermod user_name group_name` | 将用户加入用户组 |
| `groups` | 列出用户组及成员 |

### 6.3 系统与展示

| 命令 | 说明 |
| --- | --- |
| `format` | 重新格式化文件卷并切换回 `root` |
| `stat file_name` | 展示 inode、owner、group、mode、size、link 和混合索引信息 |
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

### 7.5 本地导入与混合索引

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

因为 `49152 > 7 * 4096`，`stat` 应输出非零的 `[single]` 和 `[single_data]`。如果写入偏移超过 `(7 + 1024) * 4096`，则会继续触发 `[double]`、`[double_index]` 和 `[double_data]`。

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

### 7.7 验收演示脚本章节

执行：

```bash
./scripts/demo_acceptance.sh
```

脚本会逐步展示以下内容：

| 章节 | 展示内容 |
| --- | --- |
| `0` | 初始化文件卷并使用 `root/root` 登录 |
| `1` | 命令菜单、默认用户、日志开关 |
| `2` | 多级目录、`.`、`..`、创建时写入、基础 IO |
| `3` | `r/w/rw` 打开模式控制 |
| `4` | 复制、重命名、移动、硬链接和 `unlink` |
| `5` | 本地大文件导入、混合索引、`df/free` |
| `6` | 用户、用户组、`chmod/chgrp` 文件访问控制 |
| `7` | 目录 `r/w/x` 权限分离 |
| `8` | 递归删除与空间回收 |
| `9` | `delfile/delete`、`userdel` 和 `clear` |
| `10` | 多终端命令级协同：第二终端读写共享文件，主终端同步看到变更，然后 `logout` |

快速预演使用 `./scripts/demo_acceptance.sh --fast`。该脚本适合验收现场展示；自动判定正确性仍以 `./scripts/run_stage0_tests.sh` 为准。

## 8. 测试覆盖

当前全量验证入口：

```bash
./scripts/run_stage0_tests.sh
```

该入口会执行 CTest 中的 C++ 测试、完整黑盒套件和已跟踪问题回归测试。仅执行黑盒套件时，可以使用：

```bash
./scripts/run_all_tests.sh
```

主要测试脚本：

| 脚本 | 覆盖内容 |
| --- | --- |
| `test_smoke.sh` | 登录、目录、文件创建、读写、关闭 |
| `test_format.sh` | 运行期格式化 |
| `test_format_version.sh` | 检测同尺寸旧格式卷并清晰重建 |
| `test_exclusive_lock.sh` | 两个终端同时挂载同一文件卷，并通过命令级锁互相看到文件变更 |
| `test_default_users.sh` | 默认用户 |
| `test_paths.sh` | 绝对路径、相对路径、多级路径 |
| `test_tree.sh` | 递归目录树展示和权限受限目录提示 |
| `test_open_semantics.sh` | 打开与关闭语义 |
| `test_open_modes.sh` | `r/w/rw` 模式 |
| `test_create_with_content.sh` | 创建时一次性写入 |
| `test_text_with_spaces.sh` | `write` 和 `append` 写入包含空格的文本 |
| `test_unlink.sh` | 链接计数与解绑 |
| `test_open_inode_reuse.sh` | 删除已打开链接后清理打开表，避免 inode 复用继承旧模式 |
| `test_permissions.sh` | 文件权限 |
| `test_access_control.sh` | 非所有者修改拒绝、所有者 `chmod/chgrp` 授权规则 |
| `test_directory_permissions.sh` | 目录 `r/w/x` 权限 |
| `test_directory_mutation_permissions.sh` | 目录写权限对增删改操作的约束 |
| `test_groups.sh` | 用户组、`chgrp` 和组权限 |
| `test_stat_df.sh` | `stat`、`df/free` 和一级间接索引展示 |
| `test_stat_variants.sh` | `stat` 对目录和真正硬链接的展示 |
| `test_internal_metadata.sh` | 隐藏内部元数据，同时验证用户组命令仍可使用 |
| `test_load_large_index.sh` | 本地导入与一级间接索引 |
| `test_multi_level_index.sh` | 稀疏写入触发二级间接索引 |
| `test_passwd.sh` | root 和普通用户修改密码 |
| `test_persistence.sh` | 保存和重新打开虚拟磁盘 |
| `test_recursive_delete_df.sh` | 递归删除和空间回收 |
| `test_directory_truncate.sh` | 目录跨块增长后删除尾项时回收多余目录块 |
| `test_edges.sh` | 重复创建、非法偏移、缺失文件等边界情况 |
| `test_misc_commands.sh` | `help/log/clear/append/useradd/userdel/delfile` |
| `test_link_copy_move.sh` | 链接、复制、移动组合流程 |

已跟踪问题回归位于 `scripts/known-issues/`：

| 脚本 | 覆盖内容 |
| --- | --- |
| `test_delete_large_file_releases_index.sh` | 删除大文件时回收间接索引块 |
| `test_copy_closed_source.sh` | 复制关闭状态的源文件仍使用内部原始 IO |
| `test_directory_slot_reuse.sh` | 新目录项复用已删除空槽 |
| `test_rename_directory_cycle.sh` | 拒绝将目录移动到自身或子目录 |
| `test_delete_current_directory.sh` | 拒绝删除当前目录或其祖先目录 |
| `test_large_load_small_stack.sh` | 大文件导入不依赖大栈缓冲区 |

主要 C++ 测试：

| 测试 | 覆盖内容 |
| --- | --- |
| `test_alloc` / `test_inode_alloc` | 数据块成组链接分配、inode 位图独立分配与回收 |
| `test_maxlength` / `test_maxdisk` | 最大文件长度和磁盘容量边界 |
| `test_sparse_read` | 稀疏文件未分配区域按零字节读取 |
| `test_volume_init` | 格式化后的系统 inode、会话、默认用户和初始空间统计 |
| `test_compat_api` | 只通过 `head.h` 调用旧自由函数，验证兼容转发 |

### 8.1 功能测试矩阵

| 功能域 | 核心测试 | 验收演示章节 |
| --- | --- | --- |
| 初始化、默认用户、格式化、版本检测 | `test_volume_init`、`test_smoke.sh`、`test_default_users.sh`、`test_format.sh`、`test_format_version.sh` | 0、1 |
| 简单多终端命令级协同 | `test_exclusive_lock.sh` | 1 |
| 基础 IO、打开模式、空格文本 | `test_open_semantics.sh`、`test_open_modes.sh`、`test_create_with_content.sh`、`test_text_with_spaces.sh` | 2、3 |
| 多级路径、`.`、`..` 与文件树展示 | `test_paths.sh`、`test_tree.sh` | 2 |
| 复制、移动、重命名、真正硬链接 | `test_unlink.sh`、`test_stat_variants.sh`、`test_link_copy_move.sh` | 4 |
| inode 与数据块独立分配、空间回收 | `test_inode_alloc`、`test_alloc`、`test_recursive_delete_df.sh`、`test_directory_truncate.sh` | 5、8 |
| 混合索引、本地导入、稀疏文件 | `test_maxlength`、`test_sparse_read`、`test_load_large_index.sh`、`test_multi_level_index.sh` | 5 |
| 用户、用户组、密码和文件权限 | `test_permissions.sh`、`test_access_control.sh`、`test_groups.sh`、`test_passwd.sh` | 6 |
| 目录 `r/w/x` 权限 | `test_directory_permissions.sh`、`test_directory_mutation_permissions.sh` | 7 |
| 持久化和边界输入 | `test_persistence.sh`、`test_edges.sh`、`test_misc_commands.sh` | 9 |
| 旧自由函数兼容入口 | `test_compat_api` | 全流程回归 |

## 9. 当前实现边界

当前版本适合课程设计演示和功能验证，仍有一些可以继续优化的方向：

- 文件实现了直接索引、一级间接、二级间接和三级间接地址槽；由于当前虚拟卷约 `50MB`，实际最大文件通常只会触发到二级间接索引。
- 目录使用父目录编号表达 `..`，`.` 与 `..` 由路径解析器合成，不在目录文件中显式保存。
- 普通文件的执行权限位可保存和展示，但没有实现可执行文件加载。
- 打开文件表保存在进程运行时内存中，重启后不会保留打开状态。
- 采用随写随刷策略，易于保证演示中的一致性，但性能不是主要目标。
- 当前多终端协同采用命令级全局锁串行执行，不提供真正同时写入同一文件的并行语义。
- 当前没有实现日志型文件系统、事务或崩溃恢复协议。
- 用户密码以课程设计演示数据形式保存在用户表中，没有实现加密或哈希存储。

以上边界不影响 PPT 要求中的核心文件系统功能和当前验收演示流程。
