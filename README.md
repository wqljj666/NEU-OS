# 东北大学操作系统课设-文件系统
## 开发工具
* `Linux Ubuntu`环境
* `vscode`开发
* `CMake`构建
* `C++ 17`代码
* `GCC 11.4`编译
* `Git`版本管理
* `clang`前端提示
* `clang-format`统一代码风格

## 编译与运行
在项目根目录执行：

```bash
cmake -S . -B build
cmake --build build
./build/FileSystem
```

全量测试与验收演示：

```bash
./scripts/run_stage0_tests.sh
./scripts/demo_acceptance.sh
```

更完整的代码结构、命令清单和运行流程见 [`PROJECT_GUIDE.md`](PROJECT_GUIDE.md)。


## 支持功能：
1. `Load` 导入本地文件
2. 硬链接
3. 拷贝
4. 重命名
5. 移动
6. 递归文件树展示
7. 树状用户管理
8. 用户密码修改
9. 随写随刷保证一致性
10. inode 与数据块独立分配
11. `flock` 命令级全局锁，支持简单多终端串行协同

## 框架设计：
* `VirtualDisk` 封装命令级全局锁、磁盘文件、内存映射、物理地址访问和刷新
* `VolumeManager` 负责文件卷挂载、格式化、旧格式重建和系统元数据初始化
* `InodeAllocator` 与 `BlockAllocator` 分别管理 inode 位图和数据块成组链接空闲栈
* `BlockMapper` 屏蔽直接块、一级间接、二级间接和三级间接索引细节，`FileStore` 负责 inode 生命周期与原始 IO，`FileService` 负责用户态读写语义
* `FileSystem` 组合路径、目录项、权限和文件存储模块实现高级操作，`directory.cpp` 仅保留旧自由函数兼容入口
* `VirtualDisk`、`VolumeManager`、两个分配器、`BlockMapper`、`FileStore`、`FileService`、`DirectoryStore`、`PathResolver`、`AccessControl`、`Session`、`FileSystem`、`UserManager` 和 `CommandShell` 分别承接聚焦职责
* 生产源码通过聚焦头文件协作，`head.h` 仅作为旧自由函数 API 的兼容聚合入口
* 目标是管理`50MB`的磁盘，当然也可以进行拓展。只需要在`disk`和`file`之间加一个缓冲池`buffer`再一层封装磁盘操作即可。
* 这里为了简单，让内存和磁盘一对一，可以直接拷贝
* 磁盘组织：`[superblock(4096bytes)][inode(MAX_INODE_NUMBER * 128bytes)][block(MAX_BLOCK_NUMBER * 4096bytes)]`。具体配置信息可见 `include/fs_types.h`
* `superblock` 存储 magic、格式版本、布局参数、根目录 inode、用户表 inode、用户组表 inode、inode 位图和数据块空闲栈
* `inode` 节点`128`字节 `block` 块`4096`字节
* inode 使用位图独立分配，数据块使用成组链接空闲栈独立分配
* 用户管理采用树状的结构，上级可以修改下级，下级不可以修改上级
* 用 `BlockMapper` 屏蔽多级索引，其他地方无需关心多级索引
* `.` 与 `..` 由路径解析器结合目录 `parent_inode` 合成，不额外写入目录文件
* 多个终端可挂载同一文件卷，单条命令通过 `flock` 串行执行，避免并发写入破坏一致性

## 缺点：
* 三级间接索引地址槽已实现，但当前约 `50MB` 文件卷通常只会触发到二级间接索引
* 目录使用父目录 inode 表达 `..`，没有显式保存 `.` 与 `..` 目录项
* 随写随刷，效率不佳
* 当前多终端协同为命令级串行模型，不提供真正同时写入同一文件的并行语义
