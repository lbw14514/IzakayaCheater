// BCryptHash 只在 _WIN32_WINNT 10 及以上的头文件里声明 MSYS2 的 mingw64 默认给的是 7 这里按项目支持的 Windows 10 声明
#define _WIN32_WINNT 0x0A00
#include "save_editor.h"
#include <windows.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// 夹具本身的 md5 对不上说明行尾被转换了 后面的基线全部无意义
static const char* kFixtureMd5 = "d3a12d4ad7b26bc690c4f502e72707f8";

static std::string Md5File(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::string();
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    BCRYPT_ALG_HANDLE alg = NULL;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_MD5_ALGORITHM, NULL, 0) < 0) return std::string();
    unsigned char digest[16] = {0};
    NTSTATUS status = BCryptHash(alg, NULL, 0, data.data(), (ULONG)data.size(), digest, (ULONG)sizeof(digest));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (status < 0) return std::string();

    static const char* hex = "0123456789abcdef";
    std::string out;
    for (unsigned char b : digest)
    {
        out.push_back(hex[b >> 4]);
        out.push_back(hex[b & 15]);
    }
    return out;
}

static fs::path g_temp;
static fs::path g_fixture;

// 每个用例都从夹具重新拷贝一份 前面的用例不会影响后面
static std::string FreshSave()
{
    std::error_code ec;
    fs::remove_all(g_temp, ec);
    fs::create_directories(g_temp, ec);
    fs::path work = g_temp / "working.memory";
    fs::copy_file(g_fixture, work, fs::copy_options::overwrite_existing, ec);
    if (ec) throw std::runtime_error("copy fixture failed: " + ec.message());
    return work.string();
}

// 写入会走真实的自动备份 备份目录按存档文件名存放 所以测试结束要清掉 working.memory 这一份
static void RemoveTestBackups()
{
    char local[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local))) return;
    std::error_code ec;
    fs::remove_all(std::string(local) + "\\IzakayaCheater\\save_backups\\working.memory", ec);
}

struct TempDir
{
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(g_temp, ec);
        RemoveTestBackups();
    }
};

static bool Check(const std::string& name, const std::string& path, int ret, int expectedRet, const char* expectedMd5)
{
    std::string actual = Md5File(path);
    bool ok = actual == expectedMd5 && ret == expectedRet;
    std::cout << name << " " << actual << (ok ? " OK" : " FAIL") << "\n";
    return ok;
}

static int SetFund123456(const char* path)
{
    return SaveEditor_SetFund(path, 123456);
}

// 列出的前三个角色写成等级 5
static int SetFirstThreeBondsToLevel5(const char* path)
{
    int ids[256] = {0};
    int levels[256] = {0};
    int count = SaveEditor_ListBonds(path, ids, levels, 256);
    return SaveEditor_SetBondLevels(path, ids, count >= 3 ? 3 : count, 5);
}

// 加两次 第二次的返回值才拿来比
static int AddInvitationsTwice(const char* path)
{
    SaveEditor_AddInvitations(path);
    return SaveEditor_AddInvitations(path);
}

struct Case
{
    const char* name;
    int expectedRet;
    const char* expectedMd5;
    int (*run)(const char* path);
};

// 期望值是 v0.6.3 代码在 LF 夹具上手写进来的字面量 不许拿被测代码重算
static const Case kCases[] = {
    {"set_fund", 0, "eae037d35acf63c66e1726209efcb4c8", SetFund123456},
    {"unlock_all_maps", 13, "75e03cf20438bec32227e79a46bcb3a2", SaveEditor_UnlockAllMaps},
    {"max_all_bonds", 18, "0e97a05fc9f9a3f589086d297cdd5457", SaveEditor_MaxAllBonds},
    {"set_bond_levels", 3, "b74152cf243ed00816c0ca504685851c", SetFirstThreeBondsToLevel5},
    // 夹具里 DLC2 DLC3 的 specialSkinSelection 是空对象 这两条只验不动字节
    {"dlc2_bonds", 0, "d3a12d4ad7b26bc690c4f502e72707f8", SaveEditor_SetDLC2Bonds},
    {"dlc3_bonds", 0, "d3a12d4ad7b26bc690c4f502e72707f8", SaveEditor_SetDLC3Bonds},
    {"add_invitations", 0, "0d954157188a9d62b21d8bede4fc2da3", SaveEditor_AddInvitations},
    {"add_invitations_twice", 0, "1b1e71f9e6004febd0d050011273faf5", AddInvitationsTwice},
    {"trigger_festival", 0, "b782da57196490c3731cd031673b4fa2", SaveEditor_TriggerFestival},
};

// bossId 0 与幽幽子的决战 1 饕餮挑战赛 2 怪诞料理挑战赛 3 博丽大祭 4 芙兰朵露挑战赛 5 瑞灵
static const char* kQueueBossMd5[6] = {
    "f2260e5e10144e21aa389acf76155d51",
    "209e44671af53d39bd934b0fbbdbd9fc",
    "45e0e0a8f48577905235fa856403dcaf",
    "116e3e3b5835d48213bf7940c560b591",
    "ae67b712888e03e1018458e9cc3c6028",
    "0ab6f0f8d9dea58e8a9dc86d91576b39"
};

static const char* kClearBossMd5[6] = {
    "fcc8a5e87b81d5cb0ad0d2aa4eeaabd7",
    "5af5539e367d682440e7f31c5b976b14",
    "8cd8586f0199b0028be490f56fe64abb",
    "bfa514980cb1c34e86aa2835a888f313",
    "e2b4ddeb62dcaf1a185e28f451e3c948",
    "a7f8131a3c613cb63a22f0c73f700097"
};

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: save_editor_byte_test <fixture.memory>\n";
        return 2;
    }
    g_fixture = argv[1];
    g_temp = fs::temp_directory_path() / ("izakaya-byte-" + std::to_string(GetCurrentProcessId()));
    TempDir cleanup;

    bool ok = true;
    int total = 0;
    try
    {
        std::string fixtureActual = Md5File(FreshSave());
        if (fixtureActual != kFixtureMd5)
        {
            std::cerr << "fixture md5 " << fixtureActual << " != " << kFixtureMd5
                      << " 行尾可能被转换 见 .gitattributes\n";
            return 2;
        }

        for (const Case& c : kCases)
        {
            std::string path = FreshSave();
            ok &= Check(c.name, path, c.run(path.c_str()), c.expectedRet, c.expectedMd5);
            total++;
        }
        for (int boss = 0; boss < 6; boss++)
        {
            std::string path = FreshSave();
            std::string name = "queue_boss_" + std::to_string(boss);
            ok &= Check(name, path, SaveEditor_QueueBossEvents(path.c_str(), boss), 0, kQueueBossMd5[boss]);
            total++;
        }
        for (int boss = 0; boss < 6; boss++)
        {
            std::string path = FreshSave();
            std::string name = "clear_boss_" + std::to_string(boss);
            ok &= Check(name, path, SaveEditor_SetBossCleared(path.c_str(), boss), 0, kClearBossMd5[boss]);
            total++;
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << "\n";
        return 2;
    }

    if (!ok)
    {
        std::cerr << "byte consistency failed\n";
        return 1;
    }
    std::cout << total << "/" << total << " byte consistency OK\n";
    return 0;
}
