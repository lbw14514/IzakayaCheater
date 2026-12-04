// wx 的头文件会带进 winsock2.h 而它必须排在 windows.h 前面 webview_host.h 会先把 windows.h 带进来
#include <winsock2.h>
#include "web_server.h"
#include "webview_host.h"
#include "autostart.h"
#include "trainer_injector.h"
#include <wx/wx.h>
#include <wx/display.h>
#include <wx/filename.h>
#include <wx/iconbndl.h>
#include <wx/image.h>
#include <wx/stdpaths.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <windows.h>

static const int PREFERRED_PORT = 17845;  // 本地服务首选端口 被占用就往后再试 来源待核实
static HANDLE g_uiMutex = NULL;
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif
static const int HOTKEY_BASE = 2001;  // RegisterHotKey 的 id 起点 取应用自定义值避免和别人撞
static const char* kHotkeyFeatures[] = {
    "freeze_time", "freeze_day", "freeze_night", "max_combo", "lock_patience",
    "max_mood", "instant_cook", "perfect_qte", "infinite_exp", "money_multiplier",
    "pickup_multiplier", "exp_multiplier", "move_speed_multiplier", "game_speed"
};
static const int kHotkeyKeys[] = {
    '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    VK_OEM_MINUS, VK_OEM_PLUS, VK_OEM_PERIOD, VK_OEM_2
};
static const char* kHotkeyLabels[] = {
    "Ctrl+1", "Ctrl+2", "Ctrl+3", "Ctrl+4", "Ctrl+5", "Ctrl+6", "Ctrl+7",
    "Ctrl+8", "Ctrl+9", "Ctrl+0", "Ctrl+-", "Ctrl+=", "Ctrl+.", "Ctrl+/"
};
static const int kHotkeyCount = (int)(sizeof(kHotkeyFeatures) / sizeof(kHotkeyFeatures[0]));

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((void*)-4)
#endif

namespace
{
void EnableHighDpi()
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return;

    // 新系统用 Per-Monitor V2 老系统退回去用系统级 DPI 感知
    typedef BOOL(WINAPI * SetContextFn)(void*);
    // FARPROC 直接转成别的函数指针类型 GCC 会告警 先过一道 void*
    SetContextFn setContext = (SetContextFn)(void*)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    if (setContext && setContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;

    typedef BOOL(WINAPI * SetAwareFn)();
    SetAwareFn setAware = (SetAwareFn)(void*)GetProcAddress(user32, "SetProcessDPIAware");
    if (setAware) setAware();
}

struct HighDpiInitializer
{
    HighDpiInitializer() { EnableHighDpi(); }
};

HighDpiInitializer g_highDpiInitializer;

double WindowScale(HWND hwnd)
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return 1.0;
    typedef UINT(WINAPI * GetDpiForWindowFn)(HWND);
    GetDpiForWindowFn getDpi = (GetDpiForWindowFn)(void*)GetProcAddress(user32, "GetDpiForWindow");
    if (!getDpi) return 1.0;  // Windows 10 1607 之前没有这个导出 退化成不缩放
    UINT dpi = getDpi(hwnd);
    return dpi > 0 ? dpi / 96.0 : 1.0;
}
}

static wxString ExecutableDir()
{
    wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
    return exe.GetPath();
}

static bool FindGameProcess(DWORD* gamePid)
{
    // 和注入器用同一份实现 免得新增可执行名时两边漏改一处
    return Injector_FindGame(gamePid);
}

static bool TrainerProcessRunning()
{
    HANDLE mutex = OpenMutexA(SYNCHRONIZE, FALSE, "Local\\IzakayaCheaterUi");
    if (!mutex) return false;
    CloseHandle(mutex);
    return true;
}

static bool LaunchTrainerProcess()
{
    std::string exe = wxStandardPaths::Get().GetExecutablePath().ToStdString();
    if (exe.empty()) return false;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNORMAL;
    ZeroMemory(&pi, sizeof(pi));
    BOOL ok = CreateProcessA(exe.c_str(), NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (ok)
    {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    return ok != FALSE;
}

static void WatcherThread()
{
    DWORD lastGamePid = 0;
    while (AutoStart_Enabled())
    {
        DWORD gamePid = 0;
        if (FindGameProcess(&gamePid))
        {
            bool trainerRunning = TrainerProcessRunning();
            if (gamePid != lastGamePid)
            {
                if (!trainerRunning && LaunchTrainerProcess()) lastGamePid = gamePid;
                else if (trainerRunning) lastGamePid = gamePid;
            }
        }
        else
        {
            lastGamePid = 0;
        }
        Sleep(2000);  // 2 秒轮询一次游戏进程 够快也不费 CPU 来源 估算待测
    }
    ExitProcess(0);
}

static bool StartWatcher()
{
    HANDLE mutex = CreateMutexA(NULL, FALSE, "Local\\IzakayaCheaterWatcher");
    if (!mutex) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        CloseHandle(mutex);
        return false;
    }
    std::thread(WatcherThread).detach();
    return true;
}

class CheatFrame : public wxFrame
{
    public:
    CheatFrame(const wxString& url);
    void AdjustToScreen();

    private:
    void OnSize(wxSizeEvent& event);
    void OnDpiChanged(wxDPIChangedEvent& event);
    void OnClose(wxCloseEvent& event);
    void OnHotKey(wxKeyEvent& event);
    void ApplyWindowIcon();
    wxPanel* m_panel;
};

CheatFrame::CheatFrame(const wxString& url)
    : wxFrame(NULL, wxID_ANY, wxString::FromUTF8("东方夜雀食堂修改器"), wxDefaultPosition, wxSize(1200, 830))
{
    m_panel = new wxPanel(this, wxID_ANY);
    m_panel->SetBackgroundColour(wxColour(245, 239, 230));

    ApplyWindowIcon();

    Bind(wxEVT_SIZE, &CheatFrame::OnSize, this);
    Bind(wxEVT_DPI_CHANGED, &CheatFrame::OnDpiChanged, this);
    Bind(wxEVT_CLOSE_WINDOW, &CheatFrame::OnClose, this);
    Bind(wxEVT_HOTKEY, &CheatFrame::OnHotKey, this);

    Centre();

    if (!WebViewHost::Create((HWND)m_panel->GetHWND(), url.wc_str()))
    {
        wxMessageBox(wxString::FromUTF8("无法加载 WebView2 界面 请确认 WebView2Loader.dll 与程序在同一目录 且系统已安装 WebView2 运行库"),
                     wxString::FromUTF8("启动失败"), wxOK | wxICON_ERROR);
    }

    wxString failedHotkeys;
    for (int i = 0; i < kHotkeyCount; i++)
    {
        if (!::RegisterHotKey((HWND)GetHWND(), HOTKEY_BASE + i, MOD_CONTROL | MOD_NOREPEAT, kHotkeyKeys[i]))
        {
            failedHotkeys += wxString::FromUTF8(kHotkeyLabels[i]);
            failedHotkeys += " ";
        }
    }
    if (!failedHotkeys.IsEmpty())
    {
        CallAfter([failedHotkeys]() {
            wxMessageBox(wxString::FromUTF8("以下全局快捷键被其他程序占用 未生效\n") + failedHotkeys,
                         wxString::FromUTF8("全局快捷键"), wxOK | wxICON_WARNING);
        });
    }
}

void CheatFrame::AdjustToScreen()
{
    RECT area;
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0)) return;

    double scale = WindowScale((HWND)GetHWND());
    int maxWidth = (int)((area.right - area.left) * 0.92);
    int maxHeight = (int)((area.bottom - area.top) * 0.92);
    int width = std::min((int)(1180 * scale), maxWidth);
    int height = std::min((int)(840 * scale), maxHeight);

    SetWindowPos((HWND)GetHWND(), NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
    Centre();
}

void CheatFrame::OnSize(wxSizeEvent& event)
{
    if (m_panel) m_panel->SetSize(GetClientSize());
    if (!IsIconized()) WebViewHost::Resize();
    event.Skip();
}

void CheatFrame::OnDpiChanged(wxDPIChangedEvent& event)
{
    if (m_panel) m_panel->SetSize(GetClientSize());
    WebViewHost::Resize();
    event.Skip();
}

void CheatFrame::OnClose(wxCloseEvent& event)
{
    for (int i = 0; i < kHotkeyCount; i++)
    {
        ::UnregisterHotKey((HWND)GetHWND(), HOTKEY_BASE + i);
    }
    WebViewHost::Destroy();
    WebServer::Stop();
    event.Skip();
}

void CheatFrame::OnHotKey(wxKeyEvent& event)
{
    int index = event.GetId() - HOTKEY_BASE;
    if (index < 0 || index >= kHotkeyCount)
    {
        event.Skip();
        return;
    }
    char json[128] = {0};
    _snprintf(json, sizeof(json) - 1, "{\"type\":\"toggle-feature\",\"key\":\"%s\"}", kHotkeyFeatures[index]);
    WebViewHost::PostJson(json);
    event.Skip();
}

void CheatFrame::ApplyWindowIcon()
{
    wxIcon resourceIcon(wxT("APP_ICON"), wxBITMAP_TYPE_ICO_RESOURCE);
    if (resourceIcon.IsOk())
    {
        SetIcon(resourceIcon);
        return;
    }

    // 资源图标取不到时改用 web/assets 里的 png 多尺寸拼一个 例如用 MSVC 构建没编资源的时候
    wxImage img;
    wxString path = ExecutableDir() + wxFileName::GetPathSeparator() + "web" + wxFileName::GetPathSeparator() +
                    "assets" + wxFileName::GetPathSeparator() + "game-icon.png";
    if (!img.LoadFile(path, wxBITMAP_TYPE_PNG)) return;

    wxIconBundle bundle;
    static const int sizes[] = {16, 24, 32, 48, 64, 128, 256};  // 覆盖 Windows 常用图标尺寸
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
    {
        wxImage scaled = img.Scale(sizes[i], sizes[i], wxIMAGE_QUALITY_HIGH);
        wxBitmap bitmap(scaled);
        wxIcon icon;
        icon.CopyFromBitmap(bitmap);
        bundle.AddIcon(icon);
    }
    SetIcons(bundle);
}

class MyApp : public wxApp
{
    public:
    virtual bool OnInit();
};

wxIMPLEMENT_APP(MyApp);

bool MyApp::OnInit()
{
    wxInitAllImageHandlers();

    if (wxString(GetCommandLineW()).Contains(wxT("--watch")))
    {
        if (!StartWatcher()) return false;
        wxFrame* anchor = new wxFrame(NULL, wxID_ANY, wxT("IzakayaCheater"));
        anchor->Hide();
        return true;
    }

    g_uiMutex = CreateMutexA(NULL, FALSE, "Local\\IzakayaCheaterUi");

    if (!WebServer::Start(PREFERRED_PORT))
    {
        wxMessageBox(wxString::FromUTF8("无法启动本地服务 端口可能被占用"),
                     wxString::FromUTF8("启动失败"), wxOK | wxICON_ERROR);
        return false;
    }

    wxString url = wxString::Format("http://127.0.0.1:%d/", WebServer::Port());
    CheatFrame* frame = new CheatFrame(url);
    frame->Show();
    frame->AdjustToScreen();
    return true;
}