#include "resource.h"

#include <Windows.h>
#include <bcrypt.h>
#include <CommCtrl.h>
#include <ShObjIdl.h>
#include <TlHelp32.h>
#include <WinHttp.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;

constexpr wchar_t kWindowClass[] = L"MioQolInstallerWindow";
constexpr int kPath = 1001;

// MIO_QOL_VERSION is the wide literal L"<major>.<minor>.<patch>" from CMake;
// adjacent wide literals concatenate, so every user-visible version string is
// derived from the single project() version.
#define MIO_QOL_TITLE_ZH L"MIO QoL Mod " MIO_QOL_VERSION
#define MIO_QOL_TITLE_EN L"MIO QoL Mod " MIO_QOL_VERSION
#define MIO_QOL_INSTALLED_ZH                                              \
    L"MIO QoL Mod " MIO_QOL_VERSION                                       \
    L" 安装成功。\n\n面板和护符说明会使用当前语言设置。"
#define MIO_QOL_INSTALLED_EN                                              \
    L"MIO QoL Mod " MIO_QOL_VERSION                                       \
    L" was installed.\n\nThe panel and charm descriptions use the "       \
    L"selected language setting."
constexpr int kBrowse = 1002;
constexpr int kLanguage = 1003;
constexpr int kInstall = 1004;
constexpr int kUninstall = 1005;

enum class Language : int { Automatic, Chinese, English };

struct Texts {
    const wchar_t* title;
    const wchar_t* heading;
    const wchar_t* language;
    const wchar_t* automatic;
    const wchar_t* gameFolder;
    const wchar_t* browse;
    const wchar_t* install;
    const wchar_t* uninstall;
    const wchar_t* invalid;
    const wchar_t* missing;
    const wchar_t* ready;
    const wchar_t* installed;
    const wchar_t* running;
    const wchar_t* bundledReady;
    const wchar_t* downloading;
    const wchar_t* preparing;
    const wchar_t* description;
};

constexpr Texts kZh{
    L"MIO QoL Mod 安装器", MIO_QOL_TITLE_ZH, L"语言", L"跟随系统",
    L"MIO 游戏文件夹", L"浏览…", L"一键安装 / 更新", L"一键卸载",
    L"请选择包含 mio.exe 的游戏文件夹。",
    L"缺少 MIO Mod Loader 或 Modding API。",
    L"已找到游戏和运行依赖，可以安装。", L"已安装；可以更新或卸载。",
    L"请先退出 MIO，再安装或卸载。",
#ifdef MIO_QOL_BUNDLE_RUNTIME
    L"已找到游戏，可以安装或更新。",
    L"正在准备完整运行环境…", L"正在安装完整运行环境…",
    L"完整版本安装器"};
#else
    L"缺少或版本不匹配的运行依赖；安装时会自动下载官方固定版本。",
    L"正在下载官方运行依赖…", L"正在校验并安装运行依赖…",
    L"完整版本安装器"};
#endif

constexpr Texts kEn{
    L"MIO QoL Mod Installer", MIO_QOL_TITLE_EN, L"Language",
    L"Follow system", L"MIO game folder", L"Browse…", L"Install / Update",
    L"Uninstall", L"Select the game folder containing mio.exe.",
    L"MIO Mod Loader or Modding API is missing.",
    L"The game and runtime dependencies were found. Ready to install.",
    L"Installed. You can update or uninstall the Mod.",
    L"Close MIO before installing or uninstalling.",
#ifdef MIO_QOL_BUNDLE_RUNTIME
    L"The game was found. Ready to install or update.",
    L"Preparing the complete runtime…", L"Installing the complete runtime…",
    L"Full installer"};
#else
    L"Runtime files are missing or mismatched; pinned official versions will be downloaded during installation.",
    L"Downloading official runtime files…", L"Verifying and installing runtime files…",
    L"Full installer"};
#endif

HINSTANCE g_instance{};
HWND g_window{}, g_heading{}, g_languageLabel{}, g_languageCombo{};
HWND g_pathLabel{}, g_pathEdit{}, g_browse{}, g_status{}, g_description{};
HWND g_install{}, g_uninstall{};
HFONT g_font{}, g_headingFont{};
UINT g_dpi{96};
Language g_language{Language::Automatic};
bool g_updating{}, g_statusError{};

#ifndef MIO_QOL_BUNDLE_RUNTIME
constexpr wchar_t kLoaderUrl[] =
    L"https://github.com/MIO-Modding/mod-loader/releases/download/1.0.2/winhttp.dll";
constexpr wchar_t kApiUrl[] =
    L"https://github.com/MIO-Modding/mio-modding-api/releases/download/v0.1.1/mio-modding-api.zip";
constexpr wchar_t kApiArchiveSha256[] =
    L"D58085D1854F357CB0F550A9AAE820F0416B919AE06D4C782F2354FC1E0E8517";

struct RuntimeFileSpec {
    const wchar_t* stagedName;
    const wchar_t* targetRelative;
    std::uintmax_t size;
    const wchar_t* sha256;
};

constexpr std::array<RuntimeFileSpec, 6> kRuntimeFiles{{
    {L"winhttp.dll", L"winhttp.dll", 374784,
     L"27ADA8E5EAB7F54695CECF116202E1E628778CE20700D2153090EBC303540913"},
    {L"mio-modding-api.dll", L"mods/mio-modding-api/mio-modding-api.dll",
     1157632,
     L"14FDF63C245D72CBF4C0CDA8F544ED289978E6A6E84CBB901DD76701FCE1CF68"},
    {L"mod.json", L"mods/mio-modding-api/mod.json", 150,
     L"2AB875FE14564800F044CE8E3AF4DF9B200D62AA9118303E04335DDE39486C77"},
    {L"methods.json", L"mods/mio-modding-api/methods.json", 7558136,
     L"4186C1007EB3C6C5EE5D8F98CEFAEDBBC650D2B54F734D4F5DC06DC72A224826"},
    {L"structs.json", L"mods/mio-modding-api/structs.json", 5282508,
     L"4B9AFE9B03FB778993F18B98B99C4CFCDB02DFCF51779C2B43C840C297EC2256"},
    {L"variables.json", L"mods/mio-modding-api/variables.json", 159407,
     L"B3B40092551C8560BB0F4B96E92558B25CAF914BAE4993B174DD25D7F7CC2574"},
}};
#endif

bool UseChinese() {
    if (g_language == Language::Chinese) return true;
    if (g_language == Language::English) return false;
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
}

const Texts& T() { return UseChinese() ? kZh : kEn; }

int Scale(int value) {
    return MulDiv(value, static_cast<int>(g_dpi), 96);
}

UINT SystemDpi() {
    const HDC screen = GetDC(nullptr);
    const UINT dpi = screen
        ? static_cast<UINT>(GetDeviceCaps(screen, LOGPIXELSY))
        : 96U;
    if (screen) ReleaseDC(nullptr, screen);
    return dpi ? dpi : 96U;
}

std::wstring ErrorText(DWORD code) {
    wchar_t* message{};
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<wchar_t*>(&message), 0, nullptr);
    std::wstring result = length && message ? std::wstring(message, length)
                                            : L"Windows error " + std::to_wstring(code);
    if (message) LocalFree(message);
    while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n'))
        result.pop_back();
    return result;
}

std::wstring ControlText(HWND control) {
    const int length = GetWindowTextLengthW(control);
    if (length <= 0) return {};
    std::wstring value(static_cast<std::size_t>(length + 1), L'\0');
    GetWindowTextW(control, value.data(), length + 1);
    value.resize(static_cast<std::size_t>(length));
    return value;
}

bool IsGame(const fs::path& path) {
    std::error_code error;
    return fs::is_regular_file(path / L"mio.exe", error);
}

fs::path ExecutableDirectory() {
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(
        nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (!length || length >= buffer.size()) return fs::current_path();
    buffer.resize(length);
    return fs::path(buffer).parent_path();
}

std::wstring RegistryString(HKEY root, const wchar_t* key,
                            const wchar_t* name) {
    DWORD size{};
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, nullptr, &size) !=
            ERROR_SUCCESS ||
        size < sizeof(wchar_t))
        return {};
    std::wstring value(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, value.data(),
                     &size) != ERROR_SUCCESS)
        return {};
    while (!value.empty() && value.back() == L'\0') value.pop_back();
    return value;
}

std::wstring Utf8(const std::string& text) {
    if (text.empty()) return {};
    const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                          static_cast<int>(text.size()),
                                          nullptr, 0);
    if (count <= 0) return {};
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), count);
    return result;
}

void AddLibraries(const fs::path& steam, std::vector<fs::path>& libraries) {
    if (steam.empty()) return;
    libraries.push_back(steam);
    std::ifstream input(steam / L"steamapps" / L"libraryfolders.vdf",
                        std::ios::binary);
    if (!input) return;
    std::string safeMarker;
    safeMarker.push_back(static_cast<char>(34));
    safeMarker.push_back('p');
    safeMarker.push_back('a');
    safeMarker.push_back('t');
    safeMarker.push_back('h');
    safeMarker.push_back(static_cast<char>(34));
    std::string safeLine;
    while (std::getline(input, safeLine)) {
        const std::size_t markerAt = safeLine.find(safeMarker);
        if (markerAt == std::string::npos) continue;
        const char quote = static_cast<char>(34);
        const std::size_t quoteAt =
            safeLine.find(quote, markerAt + safeMarker.size());
        if (quoteAt == std::string::npos) continue;
        const std::size_t endAt = safeLine.find(quote, quoteAt + 1);
        if (endAt == std::string::npos) continue;
        std::wstring path =
            Utf8(safeLine.substr(quoteAt + 1, endAt - quoteAt - 1));
        constexpr wchar_t slash = static_cast<wchar_t>(92);
        for (std::size_t at = 0; at + 1 < path.size();) {
            if (path[at] == slash && path[at + 1] == slash)
                path.erase(at, 1);
            else
                ++at;
        }
        if (!path.empty()) libraries.emplace_back(path);
    }
}

fs::path DetectGame() {
    fs::path current = ExecutableDirectory();
    for (int depth = 0; depth < 7 && !current.empty(); ++depth) {
        if (IsGame(current)) return current;
        const fs::path parent = current.parent_path();
        if (parent == current) break;
        current = parent;
    }
    if (IsGame(fs::current_path())) return fs::current_path();
    std::vector<fs::path> libraries;
    AddLibraries(RegistryString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam",
                                L"SteamPath"), libraries);
    AddLibraries(RegistryString(HKEY_LOCAL_MACHINE,
                                L"SOFTWARE\\WOW6432Node\\Valve\\Steam",
                                L"InstallPath"), libraries);
    AddLibraries(L"C:\\Program Files (x86)\\Steam", libraries);
    for (const auto& library : libraries) {
        const fs::path game = library / L"steamapps" / L"common" / L"MIO";
        if (IsGame(game)) return game;
    }
    return {};
}

bool MioRunning() {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W process{};
    process.dwSize = sizeof(process);
    bool found = false;
    if (Process32FirstW(snapshot, &process)) {
        do {
            if (_wcsicmp(process.szExeFile, L"mio.exe") == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &process));
    }
    CloseHandle(snapshot);
    return found;
}

#ifndef MIO_QOL_BUNDLE_RUNTIME
bool Sha256(const fs::path& path, std::wstring& digest) {
    digest.clear();
    const HANDLE file = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    BCRYPT_ALG_HANDLE algorithm{};
    BCRYPT_HASH_HANDLE hash{};
    DWORD objectSize{};
    DWORD resultSize{};
    std::vector<unsigned char> object;
    std::array<unsigned char, 32> bytes{};
    bool okay = false;

    NTSTATUS status = BCryptOpenAlgorithmProvider(
        &algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (status < 0) goto cleanup;
    status = BCryptGetProperty(
        algorithm, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize),
        &resultSize, 0);
    if (status < 0 || objectSize == 0) goto cleanup;
    object.resize(objectSize);
    status = BCryptCreateHash(algorithm, &hash, object.data(), objectSize,
                              nullptr, 0, 0);
    if (status < 0) goto cleanup;

    {
        std::array<unsigned char, 64 * 1024> buffer{};
        for (;;) {
            DWORD read{};
            if (!ReadFile(file, buffer.data(),
                          static_cast<DWORD>(buffer.size()), &read, nullptr))
                goto cleanup;
            if (read == 0) break;
            status = BCryptHashData(hash, buffer.data(), read, 0);
            if (status < 0) goto cleanup;
        }
    }

    status = BCryptFinishHash(hash, bytes.data(),
                              static_cast<ULONG>(bytes.size()), 0);
    if (status < 0) goto cleanup;
    {
        constexpr wchar_t hex[] = L"0123456789ABCDEF";
        digest.reserve(bytes.size() * 2);
        for (const unsigned char value : bytes) {
            digest.push_back(hex[value >> 4]);
            digest.push_back(hex[value & 0x0f]);
        }
    }
    okay = true;

cleanup:
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    return okay;
}

bool RuntimeFileMatches(const fs::path& path,
                        const RuntimeFileSpec& expected) {
    std::error_code error;
    if (!fs::is_regular_file(path, error) ||
        fs::file_size(path, error) != expected.size || error)
        return false;
    std::wstring digest;
    return Sha256(path, digest) &&
           _wcsicmp(digest.c_str(), expected.sha256) == 0;
}

bool OfficialRuntimeReady(const fs::path& game) {
    for (const auto& file : kRuntimeFiles) {
        if (!RuntimeFileMatches(game / file.targetRelative, file))
            return false;
    }
    return true;
}
#endif

std::vector<std::wstring> Missing(const fs::path& game) {
    std::vector<std::wstring> result;
    std::error_code error;
    for (const wchar_t* name :
         {L"methods.json", L"structs.json", L"variables.json"}) {
        if (!fs::is_regular_file(
                game / L"mods" / L"mio-modding-api" / name, error))
            result.emplace_back(
                (fs::path(L"mods") / L"mio-modding-api" / name).wstring());
        error.clear();
    }
    if (!fs::is_regular_file(game / L"winhttp.dll", error))
        result.emplace_back(L"winhttp.dll (MIO Mod Loader)");
    error.clear();
    if (!fs::is_regular_file(game / L"mods" / L"mio-modding-api" /
                                 L"mio-modding-api.dll", error))
        result.emplace_back(L"mods\\mio-modding-api\\mio-modding-api.dll");
    error.clear();
    if (!fs::is_regular_file(game / L"mods" / L"mio-modding-api" /
                                 L"mod.json", error))
        result.emplace_back(L"mods\\mio-modding-api\\mod.json");
    return result;
}

bool Installed(const fs::path& game) {
    std::error_code error;
    const fs::path directory = game / L"mods" / L"mio-qol";
    return fs::is_regular_file(directory / L"mio-qol.dll", error) &&
           fs::is_regular_file(directory / L"mod.json", error);
}

void SetStatus(const wchar_t* value, bool error) {
    g_statusError = error;
    SetWindowTextW(g_status, value);
    InvalidateRect(g_status, nullptr, TRUE);
}

void RefreshStatus() {
    const fs::path game(ControlText(g_pathEdit));
    if (MioRunning()) SetStatus(T().running, true);
    else if (!IsGame(game)) SetStatus(T().invalid, true);
#ifdef MIO_QOL_BUNDLE_RUNTIME
    else if (!Missing(game).empty()) SetStatus(T().bundledReady, false);
#else
    else if (!OfficialRuntimeReady(game)) SetStatus(T().missing, false);
#endif
    else if (Installed(game)) SetStatus(T().installed, false);
    else SetStatus(T().ready, false);
}

void UpdateLanguage() {
    g_updating = true;
    SetWindowTextW(g_window, T().title);
    SetWindowTextW(g_heading, T().heading);
    SetWindowTextW(g_languageLabel, T().language);
    SetWindowTextW(g_pathLabel, T().gameFolder);
    SetWindowTextW(g_browse, T().browse);
    SetWindowTextW(g_install, T().install);
    SetWindowTextW(g_uninstall, T().uninstall);
    SetWindowTextW(g_description, T().description);
    SendMessageW(g_languageCombo, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_languageCombo, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(T().automatic));
    SendMessageW(g_languageCombo, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"简体中文"));
    SendMessageW(g_languageCombo, CB_ADDSTRING, 0,
                 reinterpret_cast<LPARAM>(L"English"));
    SendMessageW(g_languageCombo, CB_SETCURSEL,
                 static_cast<WPARAM>(g_language), 0);
    g_updating = false;
    RefreshStatus();
}

fs::path BrowseFolder() {
    IFileDialog* dialog{};
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        return {};
    DWORD options{};
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                       FOS_PATHMUSTEXIST);
    fs::path result;
    if (SUCCEEDED(dialog->Show(g_window))) {
        IShellItem* item{};
        if (SUCCEEDED(dialog->GetResult(&item))) {
            PWSTR value{};
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &value))) {
                result = value;
                CoTaskMemFree(value);
            }
            item->Release();
        }
    }
    dialog->Release();
    return result;
}

bool WriteResource(int id, const fs::path& output, std::wstring& error) {
    const HRSRC resource =
        FindResourceW(g_instance, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!resource) {
        error = ErrorText(GetLastError());
        return false;
    }
    const HGLOBAL loaded = LoadResource(g_instance, resource);
    const void* data = loaded ? LockResource(loaded) : nullptr;
    const DWORD size = SizeofResource(g_instance, resource);
    if (!loaded || !data || !size) {
        error = ErrorText(GetLastError());
        return false;
    }
    const HANDLE file = CreateFileW(output.c_str(), GENERIC_WRITE, 0, nullptr,
                                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = ErrorText(GetLastError());
        return false;
    }
    DWORD written{};
    const bool okay = WriteFile(file, data, size, &written, nullptr) &&
                      written == size && FlushFileBuffers(file);
    const DWORD code = okay ? ERROR_SUCCESS : GetLastError();
    CloseHandle(file);
    if (!okay) {
        DeleteFileW(output.c_str());
        error = ErrorText(code);
    }
    return okay;
}

#ifndef MIO_QOL_BUNDLE_RUNTIME
bool DownloadFile(const wchar_t* url, const fs::path& output,
                  std::wstring& error) {
    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwSchemeLength = static_cast<DWORD>(-1);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url, 0, 0, &components)) {
        error = ErrorText(GetLastError());
        return false;
    }

    const std::wstring host(components.lpszHostName,
                            components.dwHostNameLength);
    std::wstring resource(components.lpszUrlPath,
                          components.dwUrlPathLength);
    if (components.lpszExtraInfo && components.dwExtraInfoLength)
        resource.append(components.lpszExtraInfo,
                        components.dwExtraInfoLength);

    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG proxy{};
    const bool haveProxy =
        WinHttpGetIEProxyConfigForCurrentUser(&proxy) != FALSE;
    const DWORD accessType =
        haveProxy && proxy.lpszProxy
            ? WINHTTP_ACCESS_TYPE_NAMED_PROXY
            : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    HINTERNET session = WinHttpOpen(
        "MIO-QoL-Installer/" MIO_QOL_VERSION_A, accessType,
        haveProxy && proxy.lpszProxy ? proxy.lpszProxy
                                    : WINHTTP_NO_PROXY_NAME,
        haveProxy && proxy.lpszProxyBypass ? proxy.lpszProxyBypass
                                          : WINHTTP_NO_PROXY_BYPASS,
        0);
    if (proxy.lpszAutoConfigUrl) GlobalFree(proxy.lpszAutoConfigUrl);
    if (proxy.lpszProxy) GlobalFree(proxy.lpszProxy);
    if (proxy.lpszProxyBypass) GlobalFree(proxy.lpszProxyBypass);
    if (!session) {
        error = ErrorText(GetLastError());
        return false;
    }

    WinHttpSetTimeouts(session, 10000, 10000, 30000, 30000);
    HINTERNET connection{};
    HINTERNET request{};
    HANDLE file = INVALID_HANDLE_VALUE;
    bool okay = false;
    do {
        connection = WinHttpConnect(session, host.c_str(),
                                    components.nPort, 0);
        if (!connection) {
            error = ErrorText(GetLastError());
            break;
        }
        const DWORD flags =
            components.nScheme == INTERNET_SCHEME_HTTPS
                ? WINHTTP_FLAG_SECURE
                : 0;
        request = WinHttpOpenRequest(
            connection, L"GET", resource.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (!request) {
            error = ErrorText(GetLastError());
            break;
        }
        DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY,
                         &redirectPolicy, sizeof(redirectPolicy));
        if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request, nullptr)) {
            error = ErrorText(GetLastError());
            break;
        }
        DWORD status{};
        DWORD statusSize = sizeof(status);
        if (!WinHttpQueryHeaders(
                request,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                WINHTTP_NO_HEADER_INDEX)) {
            error = ErrorText(GetLastError());
            break;
        }
        if (status < 200 || status >= 300) {
            error = L"HTTP " + std::to_wstring(status);
            break;
        }
        file = CreateFileW(output.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            error = ErrorText(GetLastError());
            break;
        }
        std::array<unsigned char, 64 * 1024> buffer{};
        for (;;) {
            DWORD read{};
            if (!WinHttpReadData(request, buffer.data(),
                                 static_cast<DWORD>(buffer.size()), &read)) {
                error = ErrorText(GetLastError());
                break;
            }
            if (read == 0) {
                okay = FlushFileBuffers(file) != FALSE;
                if (!okay) error = ErrorText(GetLastError());
                break;
            }
            DWORD written{};
            if (!WriteFile(file, buffer.data(), read, &written, nullptr) ||
                written != read) {
                error = ErrorText(GetLastError());
                break;
            }
        }
    } while (false);

    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if (!okay) DeleteFileW(output.c_str());
    return okay;
}

std::wstring QuoteCommandArgument(const fs::path& value) {
    return std::wstring(1, L'"') + value.wstring() +
           std::wstring(1, L'"');
}

bool ExtractZip(const fs::path& archive, const fs::path& output,
                std::wstring& error) {
    std::wstring systemDirectory(32768, L'\0');
    const UINT length = GetSystemDirectoryW(
        systemDirectory.data(), static_cast<UINT>(systemDirectory.size()));
    if (!length || length >= systemDirectory.size()) {
        error = ErrorText(GetLastError());
        return false;
    }
    systemDirectory.resize(length);
    const fs::path tar = fs::path(systemDirectory) / L"tar.exe";
    std::error_code existsError;
    if (!fs::is_regular_file(tar, existsError)) {
        error = UseChinese()
            ? L"系统缺少 tar.exe，无法解压官方 API 包。"
            : L"Windows tar.exe is unavailable; the official API package cannot be extracted.";
        return false;
    }

    std::wstring command = QuoteCommandArgument(tar) + L" -xf " +
                           QuoteCommandArgument(archive) + L" -C " +
                           QuoteCommandArgument(output);
    std::vector<wchar_t> mutableCommand(command.begin(), command.end());
    mutableCommand.push_back(L'\0');
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(tar.c_str(), mutableCommand.data(), nullptr, nullptr,
                        FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &startup, &process)) {
        error = ErrorText(GetLastError());
        return false;
    }
    CloseHandle(process.hThread);
    const DWORD wait = WaitForSingleObject(process.hProcess, 120000);
    DWORD exitCode{};
    bool okay = wait == WAIT_OBJECT_0 &&
                GetExitCodeProcess(process.hProcess, &exitCode) &&
                exitCode == 0;
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(process.hProcess, ERROR_TIMEOUT);
        error = UseChinese() ? L"解压官方 API 包超时。"
                             : L"Extracting the official API package timed out.";
    } else if (!okay) {
        error = UseChinese() ? L"无法解压官方 API 包。"
                             : L"The official API package could not be extracted.";
    }
    CloseHandle(process.hProcess);
    return okay;
}

bool VerifyStagedFile(const fs::path& path,
                      const RuntimeFileSpec& expected,
                      std::wstring& error) {
    if (RuntimeFileMatches(path, expected)) return true;
    error = UseChinese()
        ? L"下载文件校验失败：" + std::wstring(expected.stagedName)
        : L"Downloaded file verification failed: " +
              std::wstring(expected.stagedName);
    return false;
}

bool CommitRuntimeFiles(const fs::path& game,
                        const fs::path& loader,
                        const fs::path& extracted,
                        std::wstring& error) {
    const fs::path api = game / L"mods" / L"mio-modding-api";
    std::error_code directoryError;
    fs::create_directories(api, directoryError);
    if (directoryError) {
        error = Utf8(directoryError.message());
        return false;
    }

    const std::wstring suffix =
        L".tmp." + std::to_wstring(GetCurrentProcessId());
    std::array<fs::path, kRuntimeFiles.size()> targets{};
    std::array<fs::path, kRuntimeFiles.size()> temporaries{};
    std::array<fs::path, kRuntimeFiles.size()> backups{};
    std::array<bool, kRuntimeFiles.size()> hadExisting{};

    for (std::size_t index = 0; index < kRuntimeFiles.size(); ++index) {
        targets[index] = game / kRuntimeFiles[index].targetRelative;
        temporaries[index] = targets[index].wstring() + suffix;
        backups[index] =
            targets[index].wstring() + L".pre-installer.bak";
        const fs::path source =
            index == 0 ? loader
                       : extracted / kRuntimeFiles[index].stagedName;
        if (!CopyFileW(source.c_str(), temporaries[index].c_str(), FALSE)) {
            error = ErrorText(GetLastError());
            for (const auto& temporary : temporaries)
                if (!temporary.empty()) DeleteFileW(temporary.c_str());
            return false;
        }
    }

    for (std::size_t index = 0; index < kRuntimeFiles.size(); ++index) {
        std::error_code existsError;
        hadExisting[index] =
            fs::is_regular_file(targets[index], existsError);
        if (hadExisting[index] &&
            !CopyFileW(targets[index].c_str(), backups[index].c_str(),
                       FALSE)) {
            error = ErrorText(GetLastError());
            for (const auto& temporary : temporaries)
                DeleteFileW(temporary.c_str());
            return false;
        }
    }

    std::size_t committed{};
    for (; committed < kRuntimeFiles.size(); ++committed) {
        if (!MoveFileExW(temporaries[committed].c_str(),
                         targets[committed].c_str(),
                         MOVEFILE_REPLACE_EXISTING |
                             MOVEFILE_WRITE_THROUGH)) {
            error = ErrorText(GetLastError());
            break;
        }
    }
    if (committed != kRuntimeFiles.size()) {
        for (std::size_t index = 0; index < committed; ++index) {
            if (hadExisting[index])
                CopyFileW(backups[index].c_str(), targets[index].c_str(),
                          FALSE);
            else
                DeleteFileW(targets[index].c_str());
        }
        for (std::size_t index = committed;
             index < temporaries.size(); ++index)
            DeleteFileW(temporaries[index].c_str());
        return false;
    }
    return true;
}

bool InstallOfficialRuntime(const fs::path& game, std::wstring& error) {
    if (OfficialRuntimeReady(game)) return true;

    std::error_code tempError;
    const fs::path root =
        fs::temp_directory_path(tempError) /
        (L"mio-qol-installer-" +
         std::to_wstring(GetCurrentProcessId()) + L"-" +
         std::to_wstring(GetTickCount64()));
    if (tempError || !fs::create_directories(root, tempError) || tempError) {
        error = tempError ? Utf8(tempError.message())
                          : L"Unable to create a temporary directory.";
        return false;
    }
    const fs::path loader = root / L"winhttp.dll";
    const fs::path archive = root / L"mio-modding-api.zip";
    const fs::path extracted = root / L"api";
    fs::create_directories(extracted, tempError);
    if (tempError) {
        error = Utf8(tempError.message());
        fs::remove_all(root, tempError);
        return false;
    }

    bool okay = false;
    do {
        SetStatus(T().downloading, false);
        UpdateWindow(g_status);
        if (!DownloadFile(kLoaderUrl, loader, error) ||
            !VerifyStagedFile(loader, kRuntimeFiles[0], error) ||
            !DownloadFile(kApiUrl, archive, error))
            break;
        const RuntimeFileSpec archiveSpec{
            L"mio-modding-api.zip", L"", 2152741, kApiArchiveSha256};
        if (!VerifyStagedFile(archive, archiveSpec, error) ||
            !ExtractZip(archive, extracted, error))
            break;
        for (std::size_t index = 1;
             index < kRuntimeFiles.size(); ++index) {
            if (!VerifyStagedFile(
                    extracted / kRuntimeFiles[index].stagedName,
                    kRuntimeFiles[index], error))
                break;
            if (index + 1 == kRuntimeFiles.size()) okay = true;
        }
        if (!okay) break;
        SetStatus(T().preparing, false);
        UpdateWindow(g_status);
        okay = CommitRuntimeFiles(game, loader, extracted, error) &&
               OfficialRuntimeReady(game);
        if (!okay && error.empty())
            error = UseChinese() ? L"运行依赖安装后校验失败。"
                                 : L"Runtime verification failed after installation.";
    } while (false);

    tempError.clear();
    fs::remove_all(root, tempError);
    return okay;
}
#endif

#ifdef MIO_QOL_BUNDLE_RUNTIME
struct BundledFile {
    int resourceId;
    fs::path target;
};

bool InstallBundledRuntime(const fs::path& game, std::wstring& error) {
    const fs::path api = game / L"mods" / L"mio-modding-api";
    const std::array<BundledFile, 6> files{{
        {IDR_RUNTIME_LOADER, game / L"winhttp.dll"},
        {IDR_API_DLL, api / L"mio-modding-api.dll"},
        {IDR_API_MOD_JSON, api / L"mod.json"},
        {IDR_API_METHODS_JSON, api / L"methods.json"},
        {IDR_API_STRUCTS_JSON, api / L"structs.json"},
        {IDR_API_VARIABLES_JSON, api / L"variables.json"},
    }};

    std::error_code directoryError;
    fs::create_directories(api, directoryError);
    if (directoryError) {
        error = Utf8(directoryError.message());
        return false;
    }

    const std::wstring suffix =
        L".tmp." + std::to_wstring(GetCurrentProcessId());
    std::vector<fs::path> temporary;
    temporary.reserve(files.size());
    for (const auto& file : files) {
        fs::path temp = file.target.wstring() + suffix;
        if (!WriteResource(file.resourceId, temp, error)) {
            for (const auto& pending : temporary) DeleteFileW(pending.c_str());
            return false;
        }
        temporary.push_back(temp);
    }

    for (std::size_t index = 0; index < files.size(); ++index) {
        std::error_code existsError;
        if (fs::is_regular_file(files[index].target, existsError)) {
            const fs::path backup =
                files[index].target.wstring() + L".pre-personal-installer.bak";
            if (!CopyFileW(files[index].target.c_str(), backup.c_str(), FALSE)) {
                error = ErrorText(GetLastError());
                for (const auto& pending : temporary)
                    DeleteFileW(pending.c_str());
                return false;
            }
        }
        if (!MoveFileExW(temporary[index].c_str(), files[index].target.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            error = ErrorText(GetLastError());
            for (std::size_t pending = index; pending < temporary.size(); ++pending)
                DeleteFileW(temporary[pending].c_str());
            return false;
        }
    }
    return true;
}
#endif

void Message(const std::wstring& value, bool error) {
    MessageBoxW(g_window, value.c_str(), T().title,
                MB_OK | (error ? MB_ICONERROR : MB_ICONINFORMATION));
}

bool Validate(fs::path& game) {
    game = fs::path(ControlText(g_pathEdit));
    if (!IsGame(game)) {
        Message(UseChinese() ? L"所选文件夹中没有 mio.exe。"
                             : L"The selected folder does not contain mio.exe.",
                true);
        return false;
    }
    if (MioRunning()) {
        Message(T().running, true);
        return false;
    }
    return true;
}

const wchar_t* LanguageValue() {
    if (g_language == Language::Chinese) return L"zh-CN";
    if (g_language == Language::English) return L"en-US";
    return L"auto";
}

void InstallMod() {
    fs::path game;
    if (!Validate(game)) return;
    std::wstring error;
#ifdef MIO_QOL_BUNDLE_RUNTIME
    if (!InstallBundledRuntime(game, error)) {
        Message(error, true);
        RefreshStatus();
        return;
    }
#else
    if (!InstallOfficialRuntime(game, error)) {
        Message(error, true);
        RefreshStatus();
        return;
    }
#endif
    const fs::path directory = game / L"mods" / L"mio-qol";
    std::error_code directoryError;
    fs::create_directories(directory, directoryError);
    if (directoryError) {
        Message(Utf8(directoryError.message()), true);
        return;
    }
    const fs::path dll = directory / L"mio-qol.dll";
    const fs::path json = directory / L"mod.json";
    const std::wstring suffix = L".tmp." + std::to_wstring(GetCurrentProcessId());
    const fs::path dllTemp = dll.wstring() + suffix;
    const fs::path jsonTemp = json.wstring() + suffix;
    if (!WriteResource(IDR_MOD_DLL, dllTemp, error) ||
        !WriteResource(IDR_MOD_JSON, jsonTemp, error)) {
        DeleteFileW(dllTemp.c_str());
        DeleteFileW(jsonTemp.c_str());
        Message(error, true);
        return;
    }
    std::error_code existsError;
    if (fs::is_regular_file(dll, existsError)) {
        const fs::path backup = dll.wstring() + L".pre-installer.bak";
        CopyFileW(dll.c_str(), backup.c_str(), FALSE);
    }
    if (!MoveFileExW(jsonTemp.c_str(), json.c_str(), MOVEFILE_REPLACE_EXISTING |
                                                   MOVEFILE_WRITE_THROUGH) ||
        !MoveFileExW(dllTemp.c_str(), dll.c_str(), MOVEFILE_REPLACE_EXISTING |
                                                MOVEFILE_WRITE_THROUGH)) {
        error = ErrorText(GetLastError());
        DeleteFileW(dllTemp.c_str());
        DeleteFileW(jsonTemp.c_str());
        Message(error, true);
        RefreshStatus();
        return;
    }
    const fs::path configDirectory = game / L"modconfig" / L"mio-qol";
    directoryError.clear();
    fs::create_directories(configDirectory, directoryError);
    const fs::path settings = configDirectory / L"settings.ini";
    if (directoryError || !WritePrivateProfileStringW(
                              L"ui", L"language", LanguageValue(),
                              settings.c_str())) {
        Message(UseChinese()
                    ? L"Mod 已安装，但无法保存语言设置。"
                    : L"The Mod was installed, but its language setting could not be saved.",
                true);
    } else {
#ifdef MIO_QOL_BUNDLE_RUNTIME
        Message(UseChinese()
                    ? L"完整版本安装成功。"
                    : L"Full version installed successfully.",
                false);
#else
        Message(UseChinese() ? MIO_QOL_INSTALLED_ZH : MIO_QOL_INSTALLED_EN,
                false);
#endif
    }
    RefreshStatus();
}

void UninstallMod() {
    fs::path game;
    if (!Validate(game)) return;
    const fs::path directory = game / L"mods" / L"mio-qol";
    const std::array<fs::path, 2> files{
        directory / L"mio-qol.dll", directory / L"mod.json"};
    for (const auto& file : files) {
        if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        if (!DeleteFileW(file.c_str())) {
            Message(ErrorText(GetLastError()), true);
            RefreshStatus();
            return;
        }
    }
    RemoveDirectoryW(directory.c_str());
    Message(UseChinese() ? L"Mod 已卸载。用户设置和备份文件已保留。"
                         : L"The Mod was uninstalled. Settings and backups were preserved.",
            false);
    RefreshStatus();
}

HWND Control(const wchar_t* className, DWORD style, int x, int y, int width,
             int height, int id) {
    HWND control = CreateWindowExW(
        0, className, L"", WS_CHILD | WS_VISIBLE | style,
        Scale(x), Scale(y), Scale(width), Scale(height),
        g_window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance,
        nullptr);
    if (control)
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
    return control;
}

void RecreateFonts() {
    HFONT newFont = CreateFontW(
        -MulDiv(9, static_cast<int>(g_dpi), 72), 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS,
        L"Microsoft YaHei UI");
    HFONT newHeadingFont = CreateFontW(
        -MulDiv(16, static_cast<int>(g_dpi), 72), 0, 0, 0, FW_SEMIBOLD,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS,
        L"Microsoft YaHei UI");
    if (!newFont || !newHeadingFont) {
        if (newFont) DeleteObject(newFont);
        if (newHeadingFont) DeleteObject(newHeadingFont);
        return;
    }

    const HFONT oldFont = g_font;
    const HFONT oldHeadingFont = g_headingFont;
    g_font = newFont;
    g_headingFont = newHeadingFont;
    const std::array<HWND, 10> controls{
        g_languageLabel, g_languageCombo, g_pathLabel, g_pathEdit, g_browse,
        g_status, g_description, g_install, g_uninstall, g_window};
    for (const HWND control : controls) {
        if (control)
            SendMessageW(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(g_font), TRUE);
    }
    if (g_heading)
        SendMessageW(g_heading, WM_SETFONT,
                     reinterpret_cast<WPARAM>(g_headingFont), TRUE);
    if (oldFont) DeleteObject(oldFont);
    if (oldHeadingFont) DeleteObject(oldHeadingFont);
}

void LayoutControls() {
    if (g_heading) MoveWindow(g_heading, Scale(24), Scale(18), Scale(300), Scale(32), TRUE);
    if (g_languageLabel) MoveWindow(g_languageLabel, Scale(340), Scale(21), Scale(90), Scale(26), TRUE);
    if (g_languageCombo) MoveWindow(g_languageCombo, Scale(440), Scale(17), Scale(165), Scale(200), TRUE);
    if (g_pathLabel) MoveWindow(g_pathLabel, Scale(24), Scale(61), Scale(560), Scale(22), TRUE);
    if (g_pathEdit) MoveWindow(g_pathEdit, Scale(24), Scale(85), Scale(465), Scale(30), TRUE);
    if (g_browse) MoveWindow(g_browse, Scale(499), Scale(84), Scale(106), Scale(32), TRUE);
    if (g_status) MoveWindow(g_status, Scale(24), Scale(126), Scale(581), Scale(30), TRUE);
    if (g_description) MoveWindow(g_description, Scale(24), Scale(164), Scale(581), Scale(48), TRUE);
    if (g_install) MoveWindow(g_install, Scale(309), Scale(229), Scale(166), Scale(38), TRUE);
    if (g_uninstall) MoveWindow(g_uninstall, Scale(485), Scale(229), Scale(120), Scale(38), TRUE);
}

void CreateControls() {
    RecreateFonts();
    g_heading = Control(L"STATIC", SS_LEFT, 24, 18, 300, 32, 0);
    SendMessageW(g_heading, WM_SETFONT,
                 reinterpret_cast<WPARAM>(g_headingFont), TRUE);
    g_languageLabel = Control(L"STATIC", SS_RIGHT, 340, 21, 90, 26, 0);
    g_languageCombo = Control(WC_COMBOBOXW,
        CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 440, 17, 165, 200,
        kLanguage);
    g_pathLabel = Control(L"STATIC", SS_LEFT, 24, 61, 560, 22, 0);
    g_pathEdit = Control(L"EDIT", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP,
                         24, 85, 465, 30, kPath);
    g_browse = Control(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP,
                       499, 84, 106, 32, kBrowse);
    g_status = Control(L"STATIC", SS_LEFT, 24, 126, 581, 30, 0);
    g_description = Control(L"STATIC", SS_LEFT, 24, 164, 581, 48, 0);
    g_install = Control(L"BUTTON", BS_DEFPUSHBUTTON | WS_TABSTOP,
                        309, 229, 166, 38, kInstall);
    g_uninstall = Control(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP,
                          485, 229, 120, 38, kUninstall);
    const fs::path detected = DetectGame();
    if (!detected.empty()) SetWindowTextW(g_pathEdit, detected.c_str());
    UpdateLanguage();
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam,
                                 LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        g_window = window;
        g_dpi = GetDpiForWindow(window);
        CreateControls();
        return 0;
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wParam);
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left,
                     suggested->bottom - suggested->top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        RecreateFonts();
        LayoutControls();
        return 0;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        if (id == kBrowse && notification == BN_CLICKED) {
            const fs::path selected = BrowseFolder();
            if (!selected.empty()) SetWindowTextW(g_pathEdit, selected.c_str());
            return 0;
        }
        if (id == kInstall && notification == BN_CLICKED) {
            InstallMod();
            return 0;
        }
        if (id == kUninstall && notification == BN_CLICKED) {
            UninstallMod();
            return 0;
        }
        if (id == kPath && notification == EN_CHANGE) {
            RefreshStatus();
            return 0;
        }
        if (id == kLanguage && notification == CBN_SELCHANGE && !g_updating) {
            const LRESULT selected =
                SendMessageW(g_languageCombo, CB_GETCURSEL, 0, 0);
            if (selected >= 0 && selected <= 2) {
                g_language = static_cast<Language>(selected);
                UpdateLanguage();
            }
            return 0;
        }
        break;
    }
    case WM_CTLCOLORSTATIC:
        if (reinterpret_cast<HWND>(lParam) == g_status) {
            SetTextColor(reinterpret_cast<HDC>(wParam),
                         g_statusError ? RGB(180, 35, 35) : RGB(20, 125, 65));
            SetBkMode(reinterpret_cast<HDC>(wParam), TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        break;
    case WM_DESTROY:
        if (g_headingFont) DeleteObject(g_headingFont);
        if (g_font) DeleteObject(g_font);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    g_instance = instance;
    g_dpi = SystemDpi();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    InitCommonControls();
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type);
    type.style = CS_HREDRAW | CS_VREDRAW;
    type.lpfnWndProc = WindowProcedure;
    type.hInstance = instance;
    type.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    type.lpszClassName = kWindowClass;
    type.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);
    if (!RegisterClassExW(&type)) {
        CoUninitialize();
        return 1;
    }
    RECT area{0, 0, Scale(630), Scale(291)};
    const DWORD style =
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    if (!AdjustWindowRectExForDpi(&area, style, FALSE, 0, g_dpi))
        AdjustWindowRectEx(&area, style, FALSE, 0);
    HWND window = CreateWindowExW(
        0, kWindowClass, L"MIO QoL Mod Installer", style, CW_USEDEFAULT,
        CW_USEDEFAULT, area.right - area.left, area.bottom - area.top, nullptr,
        nullptr, instance, nullptr);
    if (!window) {
        CoUninitialize();
        return 1;
    }
    ShowWindow(window, showCommand);
    UpdateWindow(window);
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CoUninitialize();
    return static_cast<int>(message.wParam);
}
