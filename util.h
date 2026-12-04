#pragma once
#include <windows.h>
#include <cstddef>
#include <string>

// 程序自身路径与整文件读写 全仓库只此一份 避免各自实现

// exe 完整路径 取不到返回空
std::string Util_ExePath();
// exe 所在目录 取不到返回 "."
std::string Util_ExeDir();
// exe 所在目录的宽字符版 拼宽字符路径用
std::wstring Util_ExeDirW();

enum UtilReadStatus
{
    UTIL_READ_OK = 0,
    UTIL_READ_OPEN_FAILED,  // 打不开
    UTIL_READ_SEEK_FAILED,  // 定位失败
    UTIL_READ_SIZE_FAILED,  // 取文件长度失败
    UTIL_READ_SHORT         // 没读满
};

// 整个文件读进 out 失败时 out 清空
UtilReadStatus Util_ReadFileBytes(const std::string& path, std::string& out);

enum UtilWriteStatus
{
    UTIL_WRITE_OK = 0,
    UTIL_WRITE_OPEN_FAILED,  // 打不开
    UTIL_WRITE_FAILED        // 写或关闭失败
};

// 写整个文件 失败时半成品文件保留 由调用方决定是否删
UtilWriteStatus Util_WriteFileBytes(const std::string& path, const char* data, size_t size);

enum UtilAtomicStatus
{
    UTIL_ATOMIC_OK = 0,
    UTIL_ATOMIC_WRITE_OPEN_FAILED,  // 临时文件打不开
    UTIL_ATOMIC_WRITE_FAILED,       // 临时文件没写完或关闭失败
    UTIL_ATOMIC_REPLACE_FAILED      // 原子替换失败
};

// 先写临时文件再原子替换 失败时临时文件已删掉
UtilAtomicStatus Util_WriteFileAtomic(const std::string& path, const char* data, size_t size,
                                      const char* tempSuffix);

// 启动子进程 hidden 为真时隐藏窗口 不继承句柄
// exitCode 非空时最多等 waitMs 毫秒并带出退出码 等待超时不算失败
bool Util_RunProcess(const char* application, std::string commandLine, bool hidden, DWORD* exitCode, DWORD waitMs);
