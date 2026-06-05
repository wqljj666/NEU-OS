# NEU-OS v3 验收展示流程

本文按照 `2026-操作系统课程设计验收表.docx` 的字段组织，用于验收现场逐步演示和讲解。建议由 A 主讲总体设计和底层结构，B 主讲目录/权限/文件系统业务，C 主讲命令交互、用户和测试脚本。

## 1. 验收前准备

### 1.1 需要确认的材料

- 已填写验收表：`/home/junyi/os_coursedesign/2026-操作系统课程设计验收表-NEU-OS-v3-已填写.docx`
- 项目目录：`/home/junyi/os_coursedesign/NEU-OS-filesystem_v3`
- 项目说明：`PROJECT_GUIDE.md`
- v2 到 v3 升级说明：`V2_TO_V3_UPGRADE.md`
- 分工说明：`TEAM_WORK_DIVISION.md`
- 本流程文档：`ACCEPTANCE_WALKTHROUGH.md`

验收表中的姓名、学号、班级目前使用 `A/B/C/待填写` 占位。验收前请替换为真实信息。

### 1.2 编译和测试

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v3
cmake -S . -B build -G "Unix Makefiles"
cmake --build build
./scripts/run_stage0_tests.sh
```

讲解要点：

- 项目使用 C++17、CMake、GCC、Bash 脚本。
- `run_stage0_tests.sh` 会执行 C++ 单元测试、全量黑盒测试和已修复问题回归测试。
- 重点说明测试覆盖基础功能、权限、用户组、混合索引、空间回收、持久化、边界输入和验收演示脚本。

### 1.3 推荐展示方式

验收现场可以先跑自动演示脚本，再挑重点手动解释源码：

```bash
./scripts/demo_acceptance.sh --fast
```

如果老师希望看逐步输入，则按本文第 3 节手动执行。

## 2. 验收表内容讲解顺序

### 2.1 题目和开发环境

验收表字段：题目、软件开发环境。

讲解：

- 题目是“多用户、多级目录结构文件系统的设计与实现”，实现路线是模拟 UNIX-like 文件系统。
- 虚拟磁盘文件为 `MyFileSystem`。
- 运行环境为 Linux Ubuntu / WSL2 Ubuntu。
- 开发语言与工具为 C++17、CMake、GCC、Bash、Git。
- 底层使用 `mmap()` 映射虚拟磁盘，用 `flock()` 对单条命令加全局锁，支持多个终端串行协同访问同一文件卷。

可展示源码：

```bash
sed -n '1,90p' main.cpp
sed -n '1,140p' src/disk.cpp
```

### 2.2 主要数据结构

验收表字段：文件物理结构、目录结构、空闲盘块组织结构、其它主要数据结构。

讲解：

- 文件卷组织：`superBlock + inode 区 + dataBlock 区`。
- 文件物理结构：UNIX-like inode 索引文件，`address[0..6]` 是直接索引，`address[7]` 是一级间接索引，`address[8]` 是二级间接索引，`address[9]` 是三级间接索引。
- 目录结构：目录也是文件，内容为 `dirEntry` 数组，目录项只保存文件名和 inode 号。
- 多级目录：由 `PathResolver` 解析绝对路径、相对路径、`.` 和 `..`，父目录由 `parent_inode` 表示。
- 空闲盘块：数据块使用成组链接法/空闲块栈；inode 使用超级块中的位图独立分配。
- 其它结构：`freeBlock`、`indexBlock`、`userEntry`、`groupEntry`、`Session` 打开文件表。

可展示源码：

```bash
sed -n '1,130p' include/fs_types.h
sed -n '1,130p' src/block_allocator.cpp
sed -n '1,230p' src/block_mapper.cpp
```

### 2.3 界面形式

验收表字段：界面形式。

讲解：

- 界面属于 `A. 命令行` 和 `B. 命令菜单`。
- 启动后登录用户，进入 `root:/>` 形式的命令提示符。
- `help` 会展示所有命令。

现场命令：

```text
help
```

### 2.4 基本功能

验收表字段：login、mkdir、chdir、dir、create、open、write、read、close、delete、logout、rmdir/rm、format。

讲解：

- 表中 13 项基本功能均已实现。
- `chdir` 对应项目命令 `cd`。
- `rmdir/rm` 对应 `deldir`、`delete`、`delfile`、`unlink`。
- `format` 是整个文件卷格式化，不是当前用户目录格式化。

建议在第 3 节按完整流程逐一展示。

### 2.5 新增功能

验收表字段：除基本功能外新增功能。

讲解时按这些点展开：

- `tree`：递归展示当前目录或指定目录的文件树。
- `chmod/chgrp`：UNIX-like owner/group/other 权限。
- `useradd/userdel/passwd`：用户增删和密码修改。
- `groupadd/usermod/groups`：用户组管理。
- `stat`：展示 inode、链接数、权限和混合索引。
- `df/free`：展示块和 inode 使用情况。
- `link/unlink`：真正硬链接，共享 inode 和链接计数。
- `copy/move/rename`：高级文件操作。
- `load`：从本地文件系统导入文件。
- `open r/w/rw/a`：打开模式控制。
- 命令级全局锁、多终端串行协同、持久化、旧格式检测自动重建。

### 2.6 实现方式和样例程序问题

验收表字段：实现方式，如选 A 指出样例程序中至少 5 处错误。

建议表述：

- 项目基于初版样例继续修改和重构，选择 `A. 基于样例程序修改`。
- v3 保留旧自由函数兼容入口，同时将核心逻辑拆成职责明确的模块。

可讲的样例问题：

1. inode 和数据块分配耦合，空文件也可能占用数据块；v3 拆分 `InodeAllocator` 和 `BlockAllocator`。
2. 大文件删除时容易遗漏回收间接索引块；v3 由 `BlockMapper` 统一递归回收。
3. 复制关闭状态源文件时依赖用户打开表；v3 使用内部 raw IO。
4. 目录项删除后空槽复用和尾部压缩不足；v3 的 `DirectoryStore` 支持复用与截断。
5. 目录移动/重命名可能形成目录环；v3 检查祖先关系并拒绝非法移动。
6. 权限、用户组、打开模式和格式版本校验不足；v3 增加 `AccessControl`、`Session` 和 `FS_FORMAT_VERSION`。

## 3. 手动全量展示流程

以下命令在 `./build/FileSystem` 内执行。启动前先进入项目目录：

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v3
./build/FileSystem
```

### 3.1 初始化、登录和命令菜单

输入：

```text
Y
root
root
help
users
df
```

讲解：

- `Y` 会格式化整个文件卷，旧数据全部清空。
- 默认创建 `root/root` 和 `usr1..usr8`。
- `df` 显示块、inode 和最大文件长度。

### 3.2 多级目录和基础文件操作

输入：

```text
mkdir /proj
mkdir /proj/src
cd /proj/src
cd .
cd ..
cd src
create readme hello_world
tree /proj
open readme rw
read readme
write readme 6 OSFS
append readme plus
read readme
stat readme
close readme
dir
cd /
```

讲解：

- 展示 `mkdir`、`cd/chdir`、`create`、`tree`、`open`、`read`、`write`、`close`、`dir`。
- `.` 和 `..` 不是硬写进目录文件，而是路径解析器结合 `parent_inode` 合成。
- `tree /proj` 会递归读取目录项并打印文件树，遇到无权限目录会显示 `[permission denied]`。
- `stat readme` 能看到 inode 编号、owner、group、mode、size、link、direct 索引。

### 3.3 打开模式控制

输入：

```text
open /proj/src/readme r
write /proj/src/readme 0 deny
close /proj/src/readme
open /proj/src/readme w
read /proj/src/readme
close /proj/src/readme
open /proj/src/readme rw
```

讲解：

- 只读打开不能写。
- 只写打开不能读。
- 打开状态保存在 `Session` 的运行时打开文件表中。

### 3.4 复制、重命名、移动、硬链接和删除

输入：

```text
mkdir /archive
copy /proj/src/readme /archive
rename /archive/readme /archive/readme_copy
move /archive/readme_copy /proj
link /proj/readme_copy /proj/readme_link
stat /proj/readme_copy
open /proj/readme_link r
read /proj/readme_link
stat /proj/readme_link
unlink /proj/readme_copy
read /proj/readme_link
unlink /proj/readme_link
```

讲解：

- `copy` 创建新 inode。
- `link` 创建另一个目录名指向同一个 inode。
- 两个名字的 `stat` 会显示相同 inode 和链接计数。
- 删除其中一个链接后，另一个仍可读；最后一个链接删除后才释放文件。

### 3.5 本地文件导入和混合索引

先在另一个普通终端创建本地导入文件：

```bash
perl -e 'print "B" x 49152' > /tmp/large_import.txt
```

回到文件系统输入：

```text
create /proj/imported
open /proj/imported rw
load /tmp/large_import.txt /proj/imported
stat /proj/imported
df
free
```

讲解：

- `49152 > 7 * 4096`，因此超过直接索引范围，会触发一级间接索引。
- `stat` 中应出现非零 `[single]` 和 `[single_data]`。
- `df/free` 展示块和 inode 使用数量。
- 可以补充说明：二级间接索引用 `scripts/test_multi_level_index.sh` 专门验证；三级地址槽已经实现，但 50MB 虚拟卷通常不会触发。

### 3.6 用户、密码、用户组和文件权限

输入：

```text
useradd guest guest
groupadd dev
usermod guest dev
passwd guest guest2
chgrp dev /proj/imported
chmod 640 /proj/imported
groups
login guest
guest2
open /proj/imported r
read /proj/imported
close /proj/imported
open /proj/imported w
append /proj/imported denied
```

讲解：

- `root` 可以修改任意用户密码；普通用户只能修改自己密码。
- `guest` 加入 `dev` 组后，对所属组为 `dev`、权限为 `640` 的文件可读不可写。
- 权限位解释为 owner/group/other 三组 `rwx`。
- open /proj/imported w
和 append /proj/imported denied
这样能同时说明：guest 可读，但不可写。

### 3.7 目录权限 r/w/x 分离

输入：

```text
login root
root
mkdir /secure
create /secure/known visible
chmod 604 /secure/known
chmod 701 /secure
login guest
guest2
cd /secure
dir
open known r
read known
create denied nope
login root
root
cd /
chmod 700 /secure
login guest
guest2
cd /secure
```

讲解：

- 目录 `x` 权限表示可穿越。
- 目录 `r` 权限表示可列目录。
- 目录 `w` 权限表示可增删改目录项。
- 第一次 `guest` 可进入 `/secure` 但不能 `dir`，知道文件名时可以读取 `known`。
- 去掉其他用户的目录 `x` 后，`guest` 不能再进入目录。

### 3.8 递归删除和空间回收

输入：

```text
login root
root
mkdir /tree
mkdir /tree/sub
create /tree/sub/a alpha
create /tree/sub/b beta
df
deldir /tree
df
cd /tree
```

讲解：

- `deldir` 递归删除目录树。
- 删除前后 `df` 对比可以看到空间回收。
- `cd /tree` 应失败，证明目录已删除。

### 3.9 format、持久化和退出

持久化展示建议另开一次短流程，避免破坏前面演示环境。

第一次启动选择 `Y`：

```text
mkdir /persist
create /persist/note saved
logout
```

第二次启动选择 `N`：

```text
root
root
open /persist/note r
read /persist/note
logout
```

讲解：

- `logout` 会关闭文件卷，数据保存在 `MyFileSystem` 中。
- 选择 `N` 是打开已有文件卷，不重新格式化。
- 如果在运行中输入 `format`，会重新格式化整个文件卷，并切换回 `root`。

## 4. 源码讲解路线

### 4.1 主控程序基本流程

展示：

```bash
sed -n '1,90p' main.cpp
sed -n '1,280p' src/command_shell.cpp
```

讲解：

- `main.cpp` 完成是否初始化、登录、展示帮助、进入命令循环和关闭文件卷。
- `CommandShell` 负责命令解析，不直接操作底层磁盘。

### 4.2 文件卷和磁盘结构

展示：

```bash
sed -n '1,130p' include/fs_types.h
sed -n '1,145p' src/volume_manager.cpp
sed -n '1,180p' src/disk.cpp
```

讲解：

- `superBlock` 保存 magic、version、根目录 inode、用户表 inode、用户组表 inode、inode 位图和空闲块栈。
- `VolumeManager::format()` 创建根目录、用户表、用户组表和默认用户。
- `VirtualDisk` 封装 `mmap`、命令级 `flock`、物理地址访问和刷新。

### 4.3 分配器和混合索引

展示：

```bash
sed -n '1,140p' src/inode_allocator.cpp
sed -n '1,140p' src/block_allocator.cpp
sed -n '1,230p' src/block_mapper.cpp
```

讲解：

- inode 使用位图，数据块使用成组链接空闲块栈。
- `BlockMapper` 把逻辑块映射为直接块、一级间接、二级间接或三级间接。
- 删除和截断统一通过 `releaseFrom()` 回收数据块和空索引块。

### 4.4 路径、目录和文件业务

展示：

```bash
sed -n '1,260p' src/path_resolver.cpp
sed -n '1,180p' src/directory_store.cpp
sed -n '1,430p' src/filesystem.cpp
```

讲解：

- `PathResolver` 负责绝对/相对路径、`.`、`..`。
- `DirectoryStore` 负责目录项读写、复用和尾部压缩。
- `FileSystem` 是业务外观，组合路径、目录、文件、权限和用户模块。

### 4.5 权限、用户和会话

展示：

```bash
sed -n '1,100p' src/access_control.cpp
sed -n '1,340p' src/user.cpp
sed -n '1,90p' src/session.cpp
```

讲解：

- `AccessControl` 集中判断 root、owner、group、other 权限。
- `user.cpp` 保存用户表、用户组表和密码修改逻辑。
- `Session` 保存当前目录、当前用户和打开文件表。

## 5. 成员分工讲解

### A 组长

负责总体架构、磁盘层、文件卷生命周期、分配器、块映射、底层文件存储和核心文档。重点讲 `fs_types.h`、`VirtualDisk`、`VolumeManager`、`BlockAllocator`、`BlockMapper`。

### B 组员1

负责路径解析、目录项、访问控制、文件系统业务外观和用户态文件服务。重点讲 `PathResolver`、`DirectoryStore`、`AccessControl`、`FileSystem`、`FileService`。

### C 组员2

负责命令解释器、主程序、会话、用户管理、用户组和旧 API 兼容层。重点讲 `CommandShell`、`main.cpp`、`Session`、`UserManager`、`user.cpp`、`head.h`。

## 6. 老师可能追问的问题

### Q1：这是 FAT16 吗？

答：不是。PPT 中 UNIX/Linux/FAT 是可选模拟方向，本项目选择 UNIX-like inode 文件系统路线。它使用超级块、inode 区、数据块区、混合索引和成组链接空闲块分配，而不是 FAT 表。

### Q2：format 是什么范围？

答：`format` 是整个文件卷格式化，会清空 `MyFileSystem` 并重建根目录、用户表、用户组表和默认用户，不是当前用户目录格式化。

### Q3：当前是否支持多终端同时编辑？

答：支持简单多终端交互。多个终端可以同时挂载同一个文件卷；每条命令执行前获取 `flock` 全局锁，执行后刷新并释放，因此不同终端可以串行读写公共文件。当前不是完整并行文件系统，每个终端仍有独立打开文件表，不模拟复杂的同时写同一文件和 POSIX 延迟删除语义。

### Q4：三级间接索引是否真的实现？

答：`BlockMapper` 已实现三级间接地址槽和递归映射/释放逻辑；由于虚拟磁盘约 50MB，实际最大文件通常只会触发到二级间接范围，因此三级索引主要体现为结构完整性和可扩展性。

### Q5：权限如何判断？

答：root 直接通过；非 root 按 owner、group、other 三组权限位判断。普通文件检查读写权限，目录额外区分 `r` 列目录、`w` 增删改目录项、`x` 路径穿越。

## 7. 推荐现场节奏

1. A 用 2 分钟介绍题目、环境、文件卷结构和混合索引。
2. C 启动程序，展示 `help`、`users`、登录和基础命令。
3. B 展示目录、路径、权限和文件操作。
4. A 展示 `stat`、`df/free`、混合索引和空间回收。
5. C 展示用户、密码、用户组和 `logout` 持久化。
6. 三人分别按第 5 节说明自己的模块分工。
7. 最后打开验收表，对照说明已实现功能、新增功能、特色和存在问题。
