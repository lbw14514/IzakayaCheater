#include "util.h"

#include <cstdio>
#include <cstring>

std::string Util_ExePath()
{
    char buffer[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameA(NULL, buffer, MAX_PATH);
    if (length == 0 || length >= (DWORD)MAX_PATH) return std::string();
    return std::string(buffer, length);
}

std::string Util_ExeDir()
{
    std::string path = Util_ExePath();
    if (path.empty()) return ".";
    size_t pos = path.find_last_of("\\/");
    return pos == std::string::npos ? std::string(".") : path.substr(0, pos);
}

std::wstring Util_ExeDirW()
{
    wchar_t buffer[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameW(NULL, buffer, MAX_PATH);
    if (length == 0 || length >= (DWORD)MAX_PATH) return std::wstring(L".");
    std::wstring path(buffer, length);
    size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? std::wstring(L".") : path.substr(0, pos);
}

UtilReadStatus Util_ReadFileBytes(const std::string& path, std::string& out)
{
    out.clear();
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return UTIL_READ_OPEN_FAILED;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return UTIL_READ_SEEK_FAILED; }
    long length = ftell(file);
    if (length < 0) { fclose(file); return UTIL_READ_SIZE_FAILED; }
    if (fseek(file, 0, SEEK_SET) != 0) { fclose(file); return UTIL_READ_SEEK_FAILED; }
    out.resize((size_t)length);
    size_t read = length > 0 ? fread(&out[0], 1, (size_t)length, file) : 0;
    fclose(file);
    if (read != (size_t)length) {
        out.clear();
        return UTIL_READ_SHORT;
    }
    return UTIL_READ_OK;
}

UtilWriteStatus Util_WriteFileBytes(const std::string& path, const char* data, size_t size)
{
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) return UTIL_WRITE_OPEN_FAILED;
    size_t written = size > 0 ? fwrite(data, 1, size, file) : 0;
    int closed = fclose(file);
    return written == size && closed == 0 ? UTIL_WRITE_OK : UTIL_WRITE_FAILED;
}

UtilAtomicStatus Util_WriteFileAtomic(const std::string& path, const char* data, size_t size, const char* tempSuffix)
{
    std::string temp = path + (tempSuffix ? tempSuffix : ".tmp");
    UtilWriteStatus writeStatus = Util_WriteFileBytes(temp, data, size);
    if (writeStatus != UTIL_WRITE_OK) {
        if (writeStatus == UTIL_WRITE_FAILED) DeleteFileA(temp.c_str());
        return writeStatus == UTIL_WRITE_OPEN_FAILED ? UTIL_ATOMIC_WRITE_OPEN_FAILED : UTIL_ATOMIC_WRITE_FAILED;
    }
    if (!MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(temp.c_str());
        return UTIL_ATOMIC_REPLACE_FAILED;
    }
    return UTIL_ATOMIC_OK;
}

bool Util_RunProcess(const char* application, std::string commandLine, bool hidden, DWORD* exitCode, DWORD waitMs)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = hidden ? SW_HIDE : SW_SHOWNORMAL;
    ZeroMemory(&pi, sizeof(pi));

    DWORD flags = hidden ? CREATE_NO_WINDOW : 0;
    if (!CreateProcessA(application, commandLine.empty() ? NULL : (LPSTR)commandLine.c_str(),
                        NULL, NULL, FALSE, flags, NULL, NULL, &si, &pi))
        return false;

    if (exitCode) {
        if (waitMs > 0) WaitForSingleObject(pi.hProcess, waitMs);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        *exitCode = code;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
}
