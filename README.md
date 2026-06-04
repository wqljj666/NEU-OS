# NEU-OS 文件系统 V3 UI Version

这是东北大学操作系统课程设计文件系统项目的 V3 图形界面扩展版本。本版本在保留原有命令行程序 `FileSystem`、测试脚本和文件系统核心功能的基础上，新增了基于 Qt Widgets 的桌面图形界面程序 `FileSystemUI`。

当前版本仍然是本地单机文件系统：同一个 `MyFileSystem` 文件卷不能被多个进程同时挂载。图形界面和命令行界面不要同时打开同一个文件卷。

## 主要功能

- 保留原有 CLI 命令行文件系统程序 `FileSystem`
- 新增 Qt Widgets 图形界面程序 `FileSystemUI`
- 支持创建、读取、写入、追加、删除、复制、移动、重命名文件
- 支持目录创建、目录浏览、递归删除目录
- 支持硬链接、unlink、open、close
- 支持 `chmod`、`chgrp`、`stat`、`df/free` 等管理功能
- 支持用户、用户组管理
- 支持路径参数，包括绝对路径、相对路径、`.`、`..`
- 增加 `IFileSystemClient` 抽象接口，为后续 V3.1 多端交互预留
- 新增 `LocalFileSystemClient`，当前 GUI 通过该客户端调用本地文件系统核心
- 预留 `RemoteFileSystemClient` 位置，后续可替换为 IPC/TCP 客户端

## 开发环境

- Linux Ubuntu
- C++17
- CMake
- GCC 11.4 或兼容版本
- Qt5 Widgets 或 Qt6 Widgets，可选，仅用于构建图形界面

## 编译命令行版本

如果只需要命令行版本，不需要安装 Qt：

```bash
cmake -S . -B build
cmake --build build
./build/FileSystem
```

## 编译图形界面版本

图形界面依赖 Qt Widgets。Ubuntu 可以先安装 Qt5 开发包：

```bash
sudo apt update
sudo apt install qtbase5-dev qttools5-dev-tools
```

然后重新配置并编译：

```bash
cmake -S . -B build -DBUILD_GUI=ON
cmake --build build
./build/FileSystemUI
```

如果系统没有安装 Qt，CMake 会自动跳过 `FileSystemUI`，但 `FileSystem` 和测试仍然可以正常构建。

## 图形界面使用说明

运行：

```bash
./build/FileSystemUI
```

登录页面支持：

- 初始化新文件系统
- 打开已有文件系统
- 输入用户名和密码登录

默认可以使用：

```text
用户名：root
密码：root
```

主界面包含：

- 左侧目录树
- 右侧当前目录文件列表
- 顶部当前路径、当前用户、当前用户组
- 文件和目录操作按钮
- 属性、空间统计、打开文件表、用户和用户组管理入口

注意：如果已经运行了 `./build/FileSystem` 并打开了 `MyFileSystem`，再运行 `FileSystemUI` 可能会提示文件系统已被其他进程使用。这是当前 V3 的排他锁设计。

## 运行测试

构建后可以运行 CTest：

```bash
ctest --test-dir build --output-on-failure
```

也可以运行项目脚本：

```bash
./scripts/run_stage0_tests.sh
./scripts/demo_acceptance.sh
```

## 目录结构说明

核心文件系统模块：

```text
include/
src/
main.cpp
```

图形界面模块：

```text
gui/
  main_gui.cpp
  login_dialog.*
  main_window.*
```

客户端抽象模块：

```text
include/client/
  filesystem_client.h
  filesystem_models.h
  local_filesystem_client.h
  remote_filesystem_client.h

src/client/
  local_filesystem_client.cpp
  remote_filesystem_client.cpp
```

## V3.1 多端交互预留

当前 UI 不直接调用 `VirtualDisk`、`VolumeManager`、`FileStore`、`BlockAllocator` 等底层模块，而是通过 `IFileSystemClient` 访问文件系统功能。

V3 当前使用：

```text
Qt Widgets UI -> IFileSystemClient -> LocalFileSystemClient -> FileSystem/UserManager/Session
```

后续 V3.1 可以替换为：

```text
Qt Widgets UI -> IFileSystemClient -> RemoteFileSystemClient -> IPC/TCP -> FileSystem Server
```

需要注意的是，当前核心层仍然存在 `Session::instance()` 等全局会话状态。真正实现多客户端同时访问时，需要继续引入 `SessionManager` 和每客户端独立的 `SessionContext`。

## 原有命令行功能

命令行版本仍然保留原有命令，包括但不限于：

- `create`
- `createw`
- `open`
- `write`
- `append`
- `read`
- `close`
- `delete`
- `mkdir`
- `rmdir`
- `copy`
- `move`
- `link`
- `unlink`
- `chmod`
- `chgrp`
- `stat`
- `df`
- `free`
- `useradd`
- `userdel`
- `groupadd`
- `usermod`

更完整的项目结构、命令清单和设计说明见 [`PROJECT_GUIDE.md`](PROJECT_GUIDE.md)。

## 当前限制

- 同一个 `MyFileSystem` 文件卷只允许一个活跃进程挂载
- 图形界面和命令行界面不能同时操作同一个文件卷
- V3 UI 是本地 GUI，`RemoteFileSystemClient` 仅作为 V3.1 预留
- 当前核心会话状态仍是单会话模型，后续多端版本需要进一步拆分会话管理
