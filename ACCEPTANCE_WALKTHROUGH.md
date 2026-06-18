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

```bash
perl -e  /home/junyi/os_coursedesign/NEU-OS-filesystem_v3/过秦论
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

```text
create /proj/imported
open /proj/imported rw
load /home/junyi/os_coursedesign/NEU-OS-filesystem_v3/过秦论 /proj/imported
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

补充说明：`chmod 777 /proj` 只修改 `/proj` 这个目录自身的权限，不会递归修改 `/proj/src` 或 `/proj/src/readme`。如果要让 `usr1` 读写 `/proj/src/readme`，通常需要同时保证父目录可穿越、文件本身可读写，例如：

```text
chmod 755 /proj
chmod 755 /proj/src
chmod 666 /proj/src/readme
```

其中目录需要 `x` 才能穿越路径，文件需要 `r/w` 才能读取或写入。

## 7. 推荐现场节奏

1. A 用 2 分钟介绍题目、环境、文件卷结构和混合索引。
2. C 启动程序，展示 `help`、`users`、登录和基础命令。
3. B 展示目录、路径、权限和文件操作。
4. A 展示 `stat`、`df/free`、混合索引和空间回收。
5. C 展示用户、密码、用户组和 `logout` 持久化。
6. 三人分别按第 5 节说明自己的模块分工。
7. 最后打开验收表，对照说明已实现功能、新增功能、特色和存在问题。

## 8. 健壮性拷打指令补充

本节用于老师在验收过程中临时追问“如果非法输入怎么办”“边界情况是否处理”“是否只是演示流程能跑”的场景。建议不要一开始全部执行，而是在老师追问对应功能时选取一组命令展示。

执行前建议重新启动一次程序并选择 `Y` 初始化，避免和前面的演示状态互相影响：

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v3
./build/FileSystem
```

启动后输入：

```text
Y
root
root
```

### 8.1 登录、用户和 format 权限

老师可能追问：

- 密码错误会不会直接登录？
- 普通用户能不能格式化整个系统？
- 修改密码后是否真的生效？
- 删除用户后还能不能登录？

现场指令：

```text
useradd alice 111
login alice
wrong
login alice
111
format
passwd alice 222
login alice
111
login alice
222
login root
root
userdel alice
login alice
222
```

预期现象和讲解：

- 第一次 `login alice` 输入 `wrong`，应提示密码不匹配。
- `alice` 执行 `format` 应提示 `无权限`，不能格式化文件卷。
- `passwd alice 222` 后，旧密码 `111` 登录失败，新密码 `222` 登录成功。
- `userdel alice` 后再次登录，应提示用户不存在。
- 说明：`format` 是全卷格式化，当前只允许 `root` 执行；用户表和组表存储在虚拟磁盘中，支持持久化。

### 8.2 路径解析和多级目录边界

老师可能追问：

- 绝对路径、相对路径、`.`、`..` 是否都能用？
- 访问不存在路径会不会崩溃？
- 重复创建同名目录如何处理？
- 根目录继续 `cd ..` 会怎样？

现场指令：

```text
mkdir /p
mkdir /p/q
cd /p/q
cd .
cd ..
cd q
cd ../../..
mkdir /p
cd /not_exist
tree /not_exist
```

预期现象和讲解：

- `cd .` 路径不变，`cd ..` 回到父目录。
- 在根目录附近继续 `..` 不应破坏当前路径；当前路径可以直接观察命令提示符，例如 `root:/>`。
- 重复 `mkdir /p` 应提示目录或文件已存在。
- 不存在路径应提示无此目录或路径不存在，程序继续运行。
- 说明：路径解析集中在 `PathResolver`，不会由每条命令各自拼字符串硬处理。

### 8.3 文件创建、打开模式和未打开操作

老师可能追问：

- 文件未打开能否读写？
- 只读打开是否禁止写？
- 只写打开是否禁止读？
- 重复打开、重复关闭会怎样？
- 写入偏移超过当前文件长度怎么处理？

现场指令：

```text
create /mode.txt abc
read /mode.txt
write /mode.txt 0 X
open /mode.txt r
write /mode.txt 0 Y
read /mode.txt
open /mode.txt r
close /mode.txt
close /mode.txt
open /mode.txt w
read /mode.txt
write /mode.txt 5 Z
close /mode.txt
open /mode.txt rw
read /mode.txt
append /mode.txt tail
read /mode.txt
close /mode.txt
```

预期现象和讲解：

- 未打开直接读写应被拒绝。
- 只读打开写入应提示没有写权限或未以写模式打开。
- 只写打开读取应提示未以读模式打开。
- 重复打开或重复关闭不会破坏文件系统状态。
- 偏移写入如果超过当前长度，系统会按文件逻辑扩展处理；随后 `stat /mode.txt` 可查看 size。
- 说明：打开模式记录在每个终端自己的 `Session` 打开文件表中。

### 8.4 删除、打开文件和硬链接健壮性

老师可能追问：

- 删除不存在文件会怎样？
- 删除打开文件是否会破坏打开表？
- 硬链接是否真共享 inode？
- 删除一个链接后另一个链接是否还能读？

现场指令：

```text
delete /no_file
create /origin hello
link /origin /alias
stat /origin
stat /alias
open /alias r
unlink /origin
read /alias
stat /alias
unlink /alias
read /alias
close /alias
```

预期现象和讲解：

- 删除不存在文件应提示路径不存在或无此文件。
- `stat /origin` 和 `stat /alias` 应显示相同 inode，链接计数为 `2`。
- 删除 `/origin` 后，`/alias` 仍能读取内容，链接计数降为 `1`。
- 删除最后一个链接后，文件内容释放；如果仍使用旧打开表读取，应被系统检查拦截或提示路径/打开状态问题，不应崩溃。
- 说明：本项目实现的是硬链接，目录项共享同一个 inode；最后一个链接删除才释放数据块。

### 8.5 目录权限 r/w/x 拷打

老师可能追问：

- 目录 `r`、`w`、`x` 是否真的分离？
- 有执行权限但没读权限时，能否进入目录？
- 有读权限但没执行权限时，能否访问内部文件？
- 有执行权限但没写权限时，能否创建文件？

现场指令：

```text
useradd bob bob
mkdir /perm
create /perm/known secret
chmod 604 /perm/known
chmod 701 /perm
login bob
bob
cd /perm
dir
open known r
read known
create newfile data
login root
root
cd /
chmod 604 /perm
login bob
bob
cd /perm
open /perm/known r
login root
root
chmod 777 /perm
userdel bob
```

预期现象和讲解：

- `701` 目录：其他用户有 `x`，可以 `cd /perm`；没有 `r`，所以 `dir` 被拒绝；没有 `w`，所以不能创建 `newfile`。
- `/perm/known` 文件本身是 `604`，其他用户有读权限，因此知道文件名时可以读取。
- 改成 `604` 目录后，其他用户有目录读权限但没有执行权限，不能真正穿越路径访问内部文件。
- 说明：文件权限和目录权限含义不同，目录 `x` 是路径穿越权限。

### 8.6 用户组权限和 chgrp/chmod 边界

老师可能追问：

- 用户加入组后是否立即获得组权限？
- 非 root 是否能随意改组、改权限？
- 权限数字非法会怎样？

现场指令：

```text
groupadd team
useradd member 123
create /teamfile group_data
chgrp team /teamfile
chmod 640 /teamfile
login member
123
open /teamfile r
login root
root
usermod member team
login member
123
open /teamfile r
read /teamfile
close /teamfile
chmod 999 /teamfile
chgrp root /teamfile
login root
root
userdel member
```

预期现象和讲解：

- `member` 未加入 `team` 前，不能按组权限读取 `/teamfile`。
- `usermod member team` 后，`member` 作为组成员可以读取。
- 普通用户执行 `chmod/chgrp` 应被权限规则限制。
- `chmod 999` 应被非法权限检查拦截。
- 说明：权限判断顺序是 `root -> owner -> group -> other`。

### 8.7 复制、移动和重命名边界

老师可能追问：

- 复制到不存在目录会怎样？
- 重命名成已有文件会不会覆盖？
- 目录重命名到自身子目录时是否会形成环？
- 复制目录和复制文件是否区分？

现场指令：

```text
mkdir /mv
mkdir /mv/sub
create /mv/a alpha
create /mv/b beta
copy /mv/a /not_exist
rename /mv/a /mv/b
rename /mv /mv/sub/mv
move /mv/a /mv/sub
cd /mv/sub
dir
open a r
read a
close a
```

预期现象和讲解：

- 复制到不存在目录应失败。
- 重命名成已有名字应拒绝，避免覆盖。
- 把目录重命名到自己的子目录应拒绝，避免目录环。
- 普通文件移动到合法目录后可以继续读取。
- 说明：目录环检查是多级目录结构安全性的关键点之一。

### 8.8 混合索引和大文件边界

老师可能追问：

- 文件超过直接索引后是否还能正常写入？
- 间接索引块是否在删除后回收？
- `df` 的 used/free 是否会变化？

先在普通终端准备导入文件：

```bash
perl -e 'print "C" x 49152' > /tmp/robust_large.txt
perl -e 'print "D" x 200000' > /tmp/robust_bigger.txt
```

回到文件系统执行：

```text
df
create /large1
open /large1 rw
load /tmp/robust_large.txt /large1
stat /large1
df
close /large1
delete /large1
df
create /large2
open /large2 rw
load /tmp/robust_bigger.txt /large2
stat /large2
close /large2
delete /large2
df
```

预期现象和讲解：

- `/large1` 应触发一级间接索引，`stat` 中 `[single]` 非零。
- `/large2` 文件更大，可能触发更多一级间接数据块或二级间接索引，取决于当前虚拟盘剩余空间和文件大小。
- 删除大文件后，`df` 的 used/free 应接近导入前状态，说明数据块和索引块都被回收。
- 说明：块映射和释放统一在 `BlockMapper` 中处理，避免大文件删除只释放数据块、不释放索引块的问题。

### 8.9 递归删除、目录槽复用和空间回收

老师可能追问：

- 非空目录能否直接删？
- 递归删除是否释放所有子目录和子文件？
- 删除后同名文件能否重新创建？
- 目录项空洞是否会越来越多？

现场指令：

```text
mkdir /deep
mkdir /deep/a
mkdir /deep/a/b
create /deep/a/b/file1 one
create /deep/a/b/file2 two
df
delfile /deep/a/b/file1
create /deep/a/b/file1_reuse reuse
tree /deep
deldir /deep
df
mkdir /deep
create /deep/new ok
tree /deep
```

预期现象和讲解：

- 删除文件后再创建新文件，目录项可以复用空槽。
- `deldir /deep` 会递归删除所有子目录和文件。
- 删除后重新创建 `/deep` 应成功。
- `df` 变化说明 inode 和数据块都能回收。

### 8.10 tree、stat、df/free 输出一致性

老师可能追问：

- `tree` 是否递归展示真实目录结构？
- `stat` 的 inode、链接数、权限是否和操作一致？
- `df` 和 `free` 是否一致？

现场指令：

```text
mkdir /inspect
mkdir /inspect/sub
create /inspect/sub/x xxx
link /inspect/sub/x /inspect/y
chmod 644 /inspect/sub/x
tree /inspect
stat /inspect/sub/x
stat /inspect/y
df
free
unlink /inspect/y
stat /inspect/sub/x
```

预期现象和讲解：

- `tree /inspect` 应展示 `sub/x` 和 `y`。
- 两个 `stat` 的 inode 一致，链接计数为 `2`。
- `df` 和 `free` 输出一致。
- `unlink /inspect/y` 后，链接计数降为 `1`。

### 8.11 持久化恢复拷打

老师可能追问：

- 退出后文件是否还在？
- 用户、用户组、密码修改是否持久化？
- 选择 `N` 是否不会格式化？

第一次运行：

```text
groupadd keepgrp
useradd keepuser old
passwd keepuser new
usermod keepuser keepgrp
mkdir /keep
create /keep/data persisted
chgrp keepgrp /keep/data
chmod 640 /keep/data
chmod 711 /keep
logout
```

第二次重新启动程序，选择 `N`：

```text
N
root
root
groups
login keepuser
new
open /keep/data r
read /keep/data
close /keep/data
login root
root
```

预期现象和讲解：

- `/keep/data` 仍存在，并且 `keepuser` 依靠持久化后的用户组权限可读取。
- `groups` 能看到 `keepgrp` 和 `keepuser` 的关系。
- `keepuser` 使用新密码 `new` 登录成功。
- 说明：文件、目录、权限位、用户表、用户组表都保存在虚拟磁盘文件中。

### 8.12 多终端交互拷打

老师可能追问：

- 两个终端能不能同时打开同一个文件卷？
- 第二终端写入后，第一终端能否看到？
- 第一终端未退出时，第二终端创建的新文件是否同步？

终端 1：

```text
create /shared.txt hello
open /shared.txt rw
read /shared.txt
```

保持终端 1 不退出，另开终端 2：

```bash
cd ~/os_coursedesign/NEU-OS-filesystem_v3
./build/FileSystem
```

终端 2 输入：

```text
N
root
root
open /shared.txt rw
read /shared.txt
append /shared.txt _T2
close /shared.txt
create /from_t2 yes
logout
```

回到终端 1：

```text
read /shared.txt
close /shared.txt
open /from_t2 r
read /from_t2
close /from_t2
```

预期现象和讲解：

- 终端 2 能启动并打开已有文件卷。
- 终端 2 能读到终端 1 创建的 `/shared.txt`。
- 终端 1 后续能读到追加后的 `hello_T2`。
- 终端 1 能看到终端 2 创建的 `/from_t2`。
- 说明：当前采用命令级 `flock` 全局锁，每条命令执行前刷新映射、执行后刷盘释放锁，因此是稳定的多终端串行协同，不是完整并行写入模型。

### 8.13 非法命令和参数数量

老师可能追问：

- 命令打错是否会崩溃？
- 参数缺失或多余怎么办？
- 数字参数非法怎么办？

现场指令：

```text
unknowncmd
mkdir
create
open
write /mode.txt abc content
write /mode.txt -1 content
chmod abc /mode.txt
chmod 777 /no_file
rename /mode.txt
copy /mode.txt
move /mode.txt
```

预期现象和讲解：

- 未知命令应提示命令不存在或展示帮助相关提示。
- 参数数量不足应提示格式错误或路径不存在，不应崩溃。
- 非法数字参数应被转换检查或命令逻辑拦截。
- 对不存在目标执行操作，应给出错误提示。

### 8.14 现场收尾建议

如果老师连续做了很多破坏性测试，最后可以重新初始化并跑一次快速脚本，证明系统整体仍可恢复到稳定状态：

```bash
./scripts/demo_acceptance.sh --fast
```

讲解时可以补一句：

- 健壮性测试不追求每条命令输出完全一样，关键是非法操作不会破坏文件系统、不崩溃、权限和空间统计保持一致。
- 自动回归测试脚本中已经覆盖这些边界：权限、路径、打开模式、大文件、递归删除、持久化、多终端和历史缺陷。

## 9. 编号管理与类 UNIX inode 证据链

本节用于展示系统不是简单用文件名直接保存内容，而是具备类 UNIX 文件系统的编号管理结构：目录项保存 `name -> inode` 映射，inode 再保存权限、大小、链接计数和数据块索引；数据块编号由空闲块管理器分配和回收。

建议在老师追问“哪里体现 UNIX-like”“inode 管理是否真的存在”“索引块是否只是写在文档里”时执行。为了让编号更稳定，建议重新启动程序并选择 `Y` 初始化后执行。

### 9.1 展示指令

```text
df
mkdir /meta
stat /meta

create /meta/a alpha
stat /meta/a

link /meta/a /meta/a_link
stat /meta/a
stat /meta/a_link

copy /meta/a /
stat /a

delete /a
create /reused after_delete
stat /reused

df
create /meta/sparse
open /meta/sparse rw
write /meta/sparse 0 D
write /meta/sparse 28672 S
write /meta/sparse 4222976 X
stat /meta/sparse
df
close /meta/sparse
delete /meta/sparse
df

tree /meta
logout
```

### 9.2 关键观察点

在刚格式化后的文件卷中，输出编号通常类似下面这样。具体 inode/块号会受前面是否创建过其他对象影响，不要求完全相同；验收时重点看“关系”是否成立。

1. `df` 初始状态能看到 inode 和 block 的总量、已用量、空闲量，例如：

```text
[blocks]total12411 [used]2 [free]12409 [block_size]4096
[inodes]total12411 [used]3 [free]12408
```

讲解：

- inode 总量和块总量来自虚拟文件卷布局。
- 已用 inode 通常包括根目录、用户表、用户组表等元数据。
- 这说明系统维护了独立的 inode 编号空间和数据块编号空间。

2. `mkdir /meta` 后执行 `stat /meta`：

```text
[type]DIRE [name]meta [inode]4
[owner]root [group]root [mode]755
[size]0 [link]1
[direct]0
[single]N/A
[double]N/A
```

讲解：

- 目录也有 inode，不是普通字符串路径。
- 目录是特殊类型 `DIRE`，记录 owner/group/mode/link 等元数据。
- 目录不使用普通文件的混合索引打印，所以间接索引显示为 `N/A`。

3. `create /meta/a alpha` 后执行 `stat /meta/a`：

```text
[type]FILE [name]a [inode]5
[owner]root [group]root [mode]600
[size]5 [link]1
[direct]5
[single]0
[double]0
```

讲解：

- 普通文件拥有独立 inode，例如这里是 inode `5`。
- `[direct]5` 表示文件内容所在的直接数据块编号。
- 这体现 inode 到物理块的索引关系，而不是文件名直接指向内容。

4. `link /meta/a /meta/a_link` 后分别 `stat` 两个名字：

```text
[type]FILE [name]a [inode]5
[size]5 [link]2
[direct]5

[type]FILE [name]a_link [inode]5
[size]5 [link]2
[direct]5
```

讲解：

- `a` 和 `a_link` 是两个目录项，但 inode 编号相同。
- 链接计数从 `1` 变成 `2`。
- 两个名字共享同一个数据块 `[direct]5`。
- 这是真硬链接语义，也是类 UNIX 文件系统的重要特征。

5. `copy /meta/a /` 后执行 `stat /a`：

```text
[type]FILE [name]a [inode]6
[size]5 [link]1
[direct]6
```

讲解：

- `copy` 与 `link` 不同，会分配新的 inode。
- 新文件内容相同，但 inode 和数据块编号不同。
- 这说明目录项、inode、数据块是分层管理的。

6. `delete /a` 后创建 `/reused`：

```text
[type]FILE [name]reused [inode]6
[size]12 [link]1
[direct]6
```

讲解：

- 在干净演示中，删除 `/a` 后新建 `/reused` 复用了 inode `6` 和数据块 `6`。
- 这说明 inode 位图和空闲块管理器会回收编号。
- 如果现场编号不完全相同，只要看到 `df` 空闲量回升、新文件获得合法 inode/块号，就能说明回收机制存在。

7. 创建稀疏大文件 `/meta/sparse` 并写入三个位置：

```text
write /meta/sparse 0 D
write /meta/sparse 28672 S
write /meta/sparse 4222976 X
stat /meta/sparse
```

其中：

- `0` 是第 0 个逻辑块，落在直接索引。
- `28672 = 7 * 4096`，刚好越过 7 个直接索引，触发一级间接索引。
- `4222976 = (7 + 1024) * 4096`，越过直接索引和一级间接索引范围，触发二级间接索引。

典型 `stat` 输出：

```text
[type]FILE [name]sparse [inode]7
[size]4222977 [link]1
[direct]7
[single]8
[single_data]9
[double]10
[double_index]11
[double_data]12
[triple]0
```

讲解：

- `[direct]7` 是直接数据块。
- `[single]8` 是一级间接索引块，不直接保存文件内容。
- `[single_data]9` 是一级间接索引指向的数据块。
- `[double]10` 是二级间接根索引块。
- `[double_index]11` 是二级间接中的下一级索引块。
- `[double_data]12` 是二级间接最终指向的数据块。
- `[triple]0` 表示当前文件大小尚未触发三级间接；代码结构已保留三级索引槽。

这组输出能直接证明系统实现的是“inode + 混合索引”的类 UNIX 文件物理结构，而不是简单顺序数组或 FAT 链式表。

8. 删除 `/meta/sparse` 前后对比 `df`：

```text
# 删除前
[blocks]total12411 [used]12 [free]12399
[inodes]total12411 [used]7 [free]12404

delete /meta/sparse

# 删除后
[blocks]total12411 [used]6 [free]12405
[inodes]total12411 [used]6 [free]12405
```

讲解：

- 删除大文件后，数据块和索引块都被释放。
- inode 已用量也下降。
- 这证明系统不仅分配编号，也能回收直接块、一级索引块、二级索引块及其数据块。

9. 最后 `tree /meta`：

```text
meta/
|-- a
`-- a_link
```

讲解：

- 目录树只展示目录项名字。
- `a` 和 `a_link` 在树中是两个名字，但 `stat` 证明它们指向同一个 inode。
- 这正是 UNIX 目录项和 inode 分离的核心思想。

### 9.3 可对应源码

验收时如果老师要求看代码，可以顺着下面三处讲：

```bash
sed -n '1,120p' src/inode_allocator.cpp
sed -n '1,150p' src/block_allocator.cpp
sed -n '1,210p' src/block_mapper.cpp
```

讲解口径：

- `InodeAllocator`：使用超级块中的 `inode_bitmap` 管理 inode 编号，从空闲位中分配，删除时清位回收。
- `BlockAllocator`：使用成组链接法/空闲块栈管理数据块编号，分配时弹出编号，释放时压回栈。
- `BlockMapper`：把文件逻辑块号映射为直接块、一级间接、二级间接、三级间接，并在删除时递归释放空索引块。

### 9.4 本节测试记录

本文档中的编号展示命令已在当前 v3 上执行验证，日志位置：

```bash
build/index_inode_numbering_demo.log
```

验证结果：

- 程序退出状态为 `0`，没有崩溃。
- 硬链接 `a/a_link` 显示相同 inode 和相同 direct 块。
- `copy` 显示新 inode 和新 direct 块。
- 删除后新文件复用已释放 inode/块编号。
- 稀疏写触发 `[single]`、`[single_data]`、`[double]`、`[double_index]`、`[double_data]`。
- 删除稀疏大文件后，`df` 中 used block 和 used inode 回落。
