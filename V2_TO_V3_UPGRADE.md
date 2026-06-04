# NEU-OS 文件系统：v2 到 v3 升级说明

## 1. 升级目标

v3 在 v2 已完成功能的基础上继续整理代码质量。升级过程遵循以下原则：

- 保留课程设计需要展示的文件系统功能。
- 修复已经通过测试复现的逻辑缺陷。
- 引入适量面向对象设计，加强内聚并降低耦合。
- 保持代码容易维护、测试和验收讲解。
- 不为了展示技巧引入复杂继承、模板框架或额外磁盘格式。

v2 已冻结保存。后续升级均发生在 v3 中。

## 2. 逻辑修复

v3 修复了以下问题，并为每一类问题保留回归测试：

| 问题 | v3 处理方式 |
| --- | --- |
| 删除大文件时遗漏回收间接索引块 | 删除和截断统一委托 `BlockMapper` 回收数据块与索引块 |
| 复制关闭状态的源文件可能读取失败 | 内部复制使用 `FileStore::rawRead()` / `rawWrite()`，不依赖用户态打开表 |
| 删除目录项后空槽不会复用 | `DirectoryStore::insert()` 优先复用空槽 |
| 目录可以移动到自身或子目录 | `PathResolver::isAncestorOrSelf()` 拒绝形成目录环 |
| 可以删除当前工作目录或其祖先目录 | 删除前检查当前路径与待删除目录的祖先关系 |
| 大文件操作使用按文件长度分配的栈缓冲区 | 复制、导入和读取改为固定块大小分段处理 |
| 删除已打开链接后可能遗留打开模式 | inode 最后一个链接删除时同步清理 `Session` 打开表 |
| 稀疏文件读取未分配区间行为不明确 | 未分配区间按零字节读取，并增加专项测试 |

对应回归脚本位于 `scripts/known-issues/`。

## 3. 功能补强

v3 在 v2 功能基础上补强了以下能力：

| 功能 | 说明 |
| --- | --- |
| 磁盘格式版本 | 超级块增加 magic、版本和布局参数；旧格式卷会提示并自动重建 |
| inode 独立分配 | inode 使用位图管理，不再与数据块分配耦合 |
| `stat` | 展示类型、inode、owner、group、mode、size、link 和混合索引 |
| `df` / `free` | 展示块、inode 和单文件最大长度统计 |
| 用户组 | 支持 `groupadd`、`usermod`、`groups` 和 `chgrp` |
| 文件权限 | 支持类似 UNIX 的 owner/group/other `rwx` 权限 |
| 目录权限 | 区分目录读取、写入和路径穿越权限 |
| 多级路径 | 支持绝对路径、相对路径、`.` 和 `..` |
| 多终端协同 | 使用命令级 `flock()` 串行执行命令，允许多个终端挂载同一文件卷 |
| 打开模式 | 支持 `r`、`w`、`rw` 和 `a` |
| 创建时写入 | `create file_name content...` 可在创建时写入初始内容 |

## 4. 架构升级

v2 的主要逻辑集中在 `directory.cpp`、`disk.cpp` 和 `file.cpp`。v3 将其拆分为职责明确、容易讲解的协作对象。

### 4.1 当前分层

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

路径与目录树操作由 `FileSystem` 组合 `PathResolver` 和 `DirectoryStore` 完成。文件卷初始化、挂载和关闭由 `VolumeManager` 统一编排。

### 4.2 新增核心模块

| 模块 | 职责 |
| --- | --- |
| `VirtualDisk` | 命令级全局锁、磁盘文件、`mmap()` 生命周期、物理地址访问和刷新 |
| `VolumeManager` | 文件卷挂载、格式化、旧格式重建、系统 inode 和默认用户初始化 |
| `InodeAllocator` | inode 位图初始化、分配、释放和统计 |
| `BlockAllocator` | 数据块成组链接空闲栈初始化、分配、释放和统计 |
| `BlockMapper` | 直接块、一级/二级/三级间接索引、按需分配、截断回收和删除回收 |
| `FileStore` | inode 生命周期、内部原始字节流 IO 和截断 |
| `FileService` | 用户态权限、打开状态、打开模式和读写追加 |
| `DirectoryStore` | 定长目录项读取、查找、插入、复用、清空和尾部压缩 |
| `PathResolver` | 绝对路径、相对路径、`.`、`..`、父目录和祖先关系 |
| `AccessControl` | root、owner、group、other 和目录 `rwx` 判断 |
| `Session` | 当前目录、当前用户和运行时打开文件表 |
| `UserManager` | 用户和用户组操作外观 |
| `FileSystem` | 面向命令层的文件系统用例外观 |
| `CommandShell` | 整行命令解析与分发 |

### 4.3 兼容策略

v3 保留 `head.h` 中的旧自由函数 API，旧测试仍然可以运行。生产源码已经不再包含 `head.h`，而是通过聚焦头文件调用所属模块。

新增：

- `logging.h`：日志开关声明和 `LOG` 宏。
- `user_compat.h`：旧用户自由函数的窄兼容声明。
- `test_compat_api.cpp`：只包含 `head.h`，验证旧 API 转发仍然有效。

### 4.4 主要文件收缩

| 文件 | 拆分前 | 当前 | 说明 |
| --- | ---: | ---: | --- |
| `src/directory.cpp` | `909` 行 | `75` 行 | 仅保留旧目录自由函数兼容转发 |
| `src/disk.cpp` | `384` 行 | `178` 行 | 只保留物理磁盘职责 |
| `src/file.cpp` | `412` 行 | `190` 行 | 只保留 `FileStore` 与文件元数据兼容入口 |

## 5. 测试与验收升级

v3 将普通测试、黑盒测试、历史问题回归、严格告警和 Sanitizer 验证整理为稳定流程。

### 5.1 全量自动测试

```bash
./scripts/run_stage0_tests.sh
```

该入口会执行：

- CTest 中的 `9` 条测试。
- 完整黑盒脚本套件。
- `scripts/known-issues/` 中的历史问题回归。

新增 C++ 专项测试：

| 测试 | 作用 |
| --- | --- |
| `test_inode_alloc` | 验证 inode 与数据块独立分配 |
| `test_sparse_read` | 验证稀疏读取 |
| `test_volume_init` | 验证卷格式化初始化顺序、系统 inode、默认用户和空间统计 |
| `test_compat_api` | 验证旧自由函数 API 兼容层 |

### 5.2 验收演示

```bash
./scripts/demo_acceptance.sh
```

快速预演：

```bash
./scripts/demo_acceptance.sh --fast
```

脚本分阶段展示初始化、路径、基础 IO、打开模式、复制、移动、硬链接、大文件导入、混合索引、空间统计、权限、用户组、目录权限、递归删除和持久化退出。

## 6. 当前边界

v3 已适合课程设计验收，但仍保留明确边界：

- 文件索引已增强为直接块、一级间接、二级间接和三级间接地址槽；当前约 `50MB` 文件卷通常只会触发到二级间接索引。
- `.` 与 `..` 由路径解析器合成，不作为目录项落盘。
- 普通文件执行权限位可保存和展示，但没有实现可执行文件加载。
- 打开文件表是进程内运行时状态，重启后不保留。
- 采用随写随刷策略，优先保证一致性和讲解清晰度。
- 多终端协同采用命令级串行模型，不提供真正同时写入同一文件的并行语义。
- 没有实现日志型文件系统、事务或崩溃恢复协议。
- 用户密码以课程设计演示数据形式保存，没有实现加密或哈希存储。

完整设计、命令清单和运行示例见 `PROJECT_GUIDE.md`。
