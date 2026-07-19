#include "resource.h"

#include <Windows.h>
#include <CommCtrl.h>
#include <ShObjIdl.h>
#include <TlHelp32.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;

constexpr wchar_t kWindowClass[] = L"MioQolInstallerWindow";
constexpr int kPath = 1001;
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
    const wchar_t* description;
};

constexpr Texts kZh{
    L"MIO QoL Mod 安装器", L"MIO QoL Mod 1.3.0", L"语言", L"跟随系统",
    L"MIO 游戏文件夹", L"浏览…", L"一键安装 / 更新", L"一键卸载",
    L"请选择包含 mio.exe 的游戏文件夹。",
    L"缺少 MIO Mod Loader 或 Modding API。",
    L"已找到游戏和运行依赖，可以安装。", L"已安装；可以更新或卸载。",
    L"请先退出 MIO，再安装或卸载。",
#ifdef MIO_QOL_BUNDLE_RUNTIME
    L"已找到游戏，可以安装或更新。",
    L"完整版本安装器"};
#else
    L"",
    L"安装器内嵌本 Mod，不联网。上游 Loader/API 不随包分发；安装前只检测它们是否存在。卸载会保留用户设置和备份。"};
#endif

constexpr Texts kEn{
    L"MIO QoL Mod Installer", L"MIO QoL Mod 1.3.0", L"Language",
    L"Follow system", L"MIO game folder", L"Browse…", L"Install / Update",
    L"Uninstall", L"Select the game folder containing mio.exe.",
    L"MIO Mod Loader or Modding API is missing.",
    L"The game and runtime dependencies were found. Ready to install.",
    L"Installed. You can update or uninstall the Mod.",
    L"Close MIO before installing or uninstalling.",
#ifdef MIO_QOL_BUNDLE_RUNTIME
    L"The game was found. Ready to install or update.",
    L"Full installer"};
#else
    L"",
    L"This offline installer embeds only this Mod. Upstream Loader/API files are not redistributed; their presence is checked. Uninstalling preserves settings and backups."};
#endif

HINSTANCE g_instance{};
HWND g_window{}, g_heading{}, g_languageLabel{}, g_languageCombo{};
HWND g_pathLabel{}, g_pathEdit{}, g_browse{}, g_status{}, g_description{};
HWND g_install{}, g_uninstall{};
HFONT g_font{}, g_headingFont{};
UINT g_dpi{96};
Language g_language{Language::Automatic};
bool g_updating{}, g_statusError{};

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

std::vector<std::wstring> Missing(const fs::path& game) {
    std::vector<std::wstring> result;
    std::error_code error;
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
    else if (!Missing(game).empty()) SetStatus(T().missing, true);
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
    const auto missing = Missing(game);
    if (!missing.empty()) {
        std::wstring value = UseChinese()
            ? L"无法安装，因为缺少以下运行依赖：\n\n"
            : L"Installation cannot continue because these dependencies are missing:\n\n";
        for (const auto& item : missing) value += L"• " + item + L"\n";
        Message(value, true);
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
        Message(UseChinese()
                    ? L"MIO QoL Mod 1.3.0 安装成功。\n\n面板和护符说明会使用当前语言设置。"
                    : L"MIO QoL Mod 1.3.0 was installed.\n\nThe panel and charm descriptions use the selected language setting.",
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
