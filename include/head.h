#ifndef __HEAD__
#define __HEAD__
#include <string>
#include "fs_types.h"
#include "logging.h"
#include "user_compat.h"

extern const char *TYPE2NAME[];

/* -------------------磁盘操作--------------------- */
extern bool FormatFileSystem(const char *file);  //  格式化文件系统
extern bool OpenFileSystem(const char *file);    // 打开文件系统
extern bool CloseFileSystem();                   // 关闭文件系统
extern superBlock *GetSuperBlock();              // 获取超级块
extern inode *GetInode(int index);               // 获取索引节点
extern dataBlock *GetBlock(int index);           // 获取数据块
extern indexBlock *GetIndexBlock(int index);     // 获取二级索引块
extern void PutBlock(int index, bool write);     // 写入数据块
extern void PutInode(int index, bool write);     // 写入索引节点
extern void PutSuperBlock(bool write);           // 写入超级块
extern int AllocInode();                         // 分配 inode 编号
extern void ReleaseInode(int index);             // 释放 inode 编号
extern int AllocDataBlock();                     // 分配数据编号
extern void ReleaseDataBlock(int index);         // 释放数据编号
extern void ShowDiskUsage();                     // 显示文件卷空间使用情况
// extern void FlushDisk();
/* -------------------磁盘操作--------------------- */

/* -------------------文件操作--------------------- */
// 在index文件的pos位置写入len字节buf内容，最通用的写方法
extern int Write(int index, int pos, int len, const char *buf);
// 内部原始写入：跳过用户态打开表和权限检查
extern int RawWrite(int index, int pos, int len, const char *buf);
// 在index文件的末尾追加len字节buf内容，基于write实现
extern int Append(int index, int len, const char *buf);
// 在index文件的pos位置读取len字节到buf中，最通用的读方法
extern int Read(int index, int pos, int len, char *buf);
// 内部原始读取：跳过用户态打开表和权限检查
extern int RawRead(int index, int pos, int len, char *buf);
// 在index文件的pos下标读取size的项到buf中，基于read实现，把一个文件看作一个数组
extern int ReadEntry(int index, int pos, int size, char *buf);
// 在index文件的pos下标写入size的项到buf中，基于write实现，把一个文件看作一个数组
extern int WriteEntry(int index, int pos, int size, const char *buf);
// 新建一个文件，返回文件的索引编号
extern int NewFile(file_type type, const char *file_name, const char *owner_name);
extern bool RemoveFile(int index);  // 从文件系统删除一个文件index，返回是否成功
/* -------------------文件操作--------------------- */

/* -------------------文件夹操作------------------- */
// 创建一个文件
extern bool CreateFile(const char *file_name);
// 在当前目录下打开一个文件，pos表示在目录数据项中的位置
extern int Open(const char *file_name, int *pos = nullptr);
// 在当前目录下打开一个文件，返回文件的索引编号，插入进open_file集合中
extern int OpenFile(const char *file_name, const char *mode = "rw");
// 关闭一个文件，返回是否成功，从open_file集合中删除
extern bool CloseFile(const char *file_name);
// 删除一个文件，返回是否成功，基于 RemoveFile 实现
extern bool DeleteFile(const char *file_name);
// 删除一个目录，返回是否成功，基于DeleteFile和RemoveFile实现
extern bool DeleteDir(const char *dir_name);
// 在当前目录下创建一个目录，返回是否成功
extern bool CreateDir(const char *dir_name);
// 在当前目录下进入一个目录，返回是否成功
extern bool NextDir(const char *dir_name);
// 读取指定目录项index的所有项进files文件，len和files为返回值
extern bool ReadDir(int index, int *len, int *files);
// 显示当前目录下的内容
extern void ShowDir();
// 返回上一级目录
extern bool LastDir();
// 返回当前目录的名字
extern const char *NowDir();
// 返回当前目录的绝对路径
extern std::string GetPath();
// 重命名
extern bool Rename(const char *old_name, const char *new_name);
// 移动文件到指定目录，返回是否成功
extern bool Move(const char *file, const char *dir);
// 拷贝文件到指定目录，返回是否成功
extern bool Copy(const char *file, const char *dir);
// 检查一个文件是否打开
extern bool IsOpen(int fd);
extern bool CanRead(int fd);
extern bool CanWrite(int fd);
extern int GetLinkCount(int index);
extern void SetLinkCount(int index, int count);
extern int GetMode(int index);
extern void SetMode(int index, int mode);
extern bool CanReadFile(int index);
extern bool CanWriteFile(int index);
extern bool CanExecuteFile(int index);
extern bool Chmod(const char *file_name, int mode);
extern bool Chgrp(const char *file_name, const char *group);
extern bool ShowStat(const char *file_name);
/* -------------------文件夹操作------------------- */

/* -------------------用户管理--------------------- */
// 用户兼容入口集中声明在 user_compat.h。
extern bool ValidateCurrent(int index);
/* -------------------用户管理--------------------- */

/* -------------------命令------------------------- */
// 读取文件，基于Read实现，读取每个字节，中间可能会空隙
extern void ReadFile(const char *file);
// 硬链接
extern bool Link(const char *src, const char *dst);
// 将本地文件系统的文件导入至该文件系统
extern bool Load(const char *src, const char *file);
/* -------------------命令------------------------- */

#endif  // __HEAD__
