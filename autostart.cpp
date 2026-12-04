#include "autostart.h"
#include "util.h"
#include <windows.h>
#include <string>

static const char* kTaskName = "IzakayaCheaterAutoStart";
static const char* kMarkerKey = "Software\\IzakayaCheater";
static const char* kMarkerValue = "AutoStart";

static bool SetMarker(bool enabled)
{
    HKEY key = NULL;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, kMarkerKey, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL) != ERROR_SUCCESS)
        return false;
    DWORD value = enabled ? 1 : 0;
    LONG result = RegSetValueExA(key, kMarkerValue, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

// 跑一条命令并等它退出 启动失败按 -1 处理 schtasks 通常 1 秒内返回 15 秒算兜底
static int RunHidden(const std::string& command)
{
    DWORD code = 0;
    if (!Util_RunProcess(NULL, command, true, &code, 15000)) return -1;
    return (int)code;
}

bool AutoStart_Enabled()
{
    HKEY key = NULL;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, kMarkerKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    LONG result = RegQueryValueExA(key, kMarkerValue, NULL, &type, (LPBYTE)&value, &size);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_DWORD && value != 0;
}

bool AutoStart_Set(bool enabled, std::string* error)
{
    std::string exe = Util_ExePath();
    if (exe.empty())
    {
        if (error) *error = "无法获取程序路径";
        return false;
    }

    if (enabled)
    {
        std::string command = "schtasks.exe /Create /TN \"" + std::string(kTaskName) +
                              "\" /SC ONLOGON /RL HIGHEST /F /TR \"\\\"" + exe + "\\\" --watch\"";
        int code = RunHidden(command);
        if (code != 0)
        {
            if (error) *error = "创建登录任务失败 " + std::to_string(code);
            return false;
        }
        if (!SetMarker(true))
        {
            if (error) *error = "写入启动标记失败";
            return false;
        }
        return true;
    }

    // 任务可能本来就不存在 删不掉不影响结果 只清标记
    RunHidden("schtasks.exe /Delete /TN \"" + std::string(kTaskName) + "\" /F");
    if (!SetMarker(false))
    {
        if (error) *error = "清除启动标记失败";
        return false;
    }
    return true;
}

bool AutoStart_StartWatcher()
{
    std::string exe = Util_ExePath();
    if (exe.empty()) return false;
    return Util_RunProcess(exe.c_str(), "\"" + exe + "\" --watch", true, NULL, 0);
}
