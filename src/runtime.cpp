#include "runtime.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>

namespace MioQol::Runtime {

HMODULE module = nullptr;
std::atomic_bool running = true;
std::atomic_bool hooksReady = false;
std::atomic_bool reducedCharmCost = true;
std::atomic_bool noHit = false;
std::atomic_bool zeroDamage = false;
std::atomic_bool infiniteDoubleJump = false;
std::atomic_bool zeroEnergyCost = false;
std::atomic_uint32_t outgoingDamageMultiplierIndex = 1;
std::atomic_bool ignoreWind = false;
std::atomic_bool ignoreIce = false;
std::atomic_bool forceSelfAwarenessHud = true;
std::atomic_bool forceAnalyzerHud = true;
std::atomic_bool forceTrinketEdit = true;
std::atomic_bool liveMapReveal = true;
std::atomic_uint32_t moneyMultiplierIndex = 0;
std::atomic_bool overlayVisible = true;
std::atomic_uint32_t uiLanguage =
    static_cast<std::uint32_t>(UiLanguage::Auto);

namespace {

std::string g_modId = "local.mio-qol";
std::mutex g_errorMutex;
std::wstring g_hookError;

std::filesystem::path GameDirectory() {
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                            static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) {
        return std::filesystem::current_path();
    }
    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path SettingsPath() {
    return GameDirectory() / L"modconfig" / L"mio-qol" / L"settings.ini";
}

bool ReadBool(const wchar_t* key, bool defaultValue) {
    const auto path = SettingsPath();
    return GetPrivateProfileIntW(L"features", key, defaultValue ? 1 : 0,
                                 path.c_str()) != 0;
}

std::uint32_t ReadUInt(const wchar_t* key, std::uint32_t defaultValue) {
    const auto path = SettingsPath();
    return static_cast<std::uint32_t>(GetPrivateProfileIntW(
        L"features", key, static_cast<int>(defaultValue), path.c_str()));
}

void WriteBool(const wchar_t* key, bool value) {
    const auto path = SettingsPath();
    WritePrivateProfileStringW(L"features", key, value ? L"1" : L"0",
                               path.c_str());
}

void WriteUInt(const wchar_t* key, std::uint32_t value) {
    const auto path = SettingsPath();
    const std::wstring text = std::to_wstring(value);
    WritePrivateProfileStringW(L"features", key, text.c_str(), path.c_str());
}

std::wstring ReadString(const wchar_t* section, const wchar_t* key,
                        const wchar_t* defaultValue) {
    const auto path = SettingsPath();
    std::wstring value(64, L'\0');
    const DWORD length = GetPrivateProfileStringW(
        section, key, defaultValue, value.data(),
        static_cast<DWORD>(value.size()), path.c_str());
    value.resize(length);
    return value;
}

void WriteString(const wchar_t* section, const wchar_t* key,
                 const wchar_t* value) {
    const auto path = SettingsPath();
    WritePrivateProfileStringW(section, key, value, path.c_str());
}

UiLanguage ReadUiLanguage() {
    const std::wstring value = ReadString(L"ui", L"language", L"auto");
    if (_wcsicmp(value.c_str(), L"zh-CN") == 0 ||
        _wcsicmp(value.c_str(), L"zh-Hans") == 0 ||
        _wcsicmp(value.c_str(), L"chinese") == 0) {
        return UiLanguage::SimplifiedChinese;
    }
    if (_wcsicmp(value.c_str(), L"en-US") == 0 ||
        _wcsicmp(value.c_str(), L"en") == 0 ||
        _wcsicmp(value.c_str(), L"english") == 0) {
        return UiLanguage::English;
    }
    return UiLanguage::Auto;
}

const wchar_t* UiLanguageValue(UiLanguage language) {
    switch (language) {
    case UiLanguage::SimplifiedChinese:
        return L"zh-CN";
    case UiLanguage::English:
        return L"en-US";
    default:
        return L"auto";
    }
}

} // namespace

void SetModId(const char* id) {
    if (id != nullptr && *id != '\0') {
        g_modId = id;
    }
}

const char* ModId() {
    return g_modId.c_str();
}

void Log(const char* message) {
    if (message == nullptr) {
        return;
    }
    std::printf("[%s] %s\n", ModId(), message);
    std::fflush(stdout);
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
}

void Log(const std::string& message) {
    Log(message.c_str());
}

// Temporary diagnostic sink: a small, self-capped text log next to settings.ini
// so a HUD verification run can be inspected without attaching to the console.
// Uses the Win32 file API only, so it builds with both MSVC and MinGW.
void AppendDiagnostic(const char* message) {
    static std::atomic_int written{0};
    if (message == nullptr || written.load(std::memory_order_relaxed) >= 400) {
        return;
    }
    written.fetch_add(1, std::memory_order_relaxed);

    const auto path = SettingsPath().parent_path() / L"diagnostic.log";
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);

    const HANDLE file = CreateFileW(
        path.c_str(), FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    DWORD writtenBytes = 0;
    const DWORD length = static_cast<DWORD>(std::strlen(message));
    WriteFile(file, message, length, &writtenBytes, nullptr);
    WriteFile(file, "\n", 1, &writtenBytes, nullptr);
    CloseHandle(file);
}

void SetHookError(std::wstring message) {
    std::lock_guard lock(g_errorMutex);
    g_hookError = std::move(message);
}

std::wstring HookError() {
    std::lock_guard lock(g_errorMutex);
    return g_hookError;
}

void LoadSettings() {
    const auto path = SettingsPath();
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);

    reducedCharmCost.store(ReadBool(L"reduced_charm_cost", true),
                           std::memory_order_relaxed);
    noHit.store(ReadBool(L"no_hit", false), std::memory_order_relaxed);
    zeroDamage.store(ReadBool(L"zero_damage", false),
                     std::memory_order_relaxed);
    infiniteDoubleJump.store(ReadBool(L"infinite_double_jump", false),
                             std::memory_order_relaxed);
    zeroEnergyCost.store(ReadBool(L"zero_energy_cost", false),
                         std::memory_order_relaxed);
    std::uint32_t multiplierIndex =
        ReadUInt(L"outgoing_damage_multiplier_index", 1);
    if (multiplierIndex >= 6) {
        multiplierIndex = 1;
    }
    outgoingDamageMultiplierIndex.store(multiplierIndex,
                                        std::memory_order_relaxed);
    ignoreWind.store(ReadBool(L"ignore_wind", false),
                     std::memory_order_relaxed);
    ignoreIce.store(ReadBool(L"ignore_ice", false),
                    std::memory_order_relaxed);
    forceSelfAwarenessHud.store(ReadBool(L"force_self_awareness_hud", true),
                                std::memory_order_relaxed);
    forceAnalyzerHud.store(ReadBool(L"force_analyzer_hud", true),
                           std::memory_order_relaxed);
    forceTrinketEdit.store(ReadBool(L"force_trinket_edit", true),
                           std::memory_order_relaxed);
    liveMapReveal.store(ReadBool(L"live_map_reveal", true),
                        std::memory_order_relaxed);
    std::uint32_t moneyIndex = ReadUInt(L"money_multiplier_index", 0);
    if (moneyIndex >= 7) {
        moneyIndex = 0;
    }
    moneyMultiplierIndex.store(moneyIndex, std::memory_order_relaxed);
    overlayVisible.store(ReadBool(L"overlay_visible", true),
                         std::memory_order_relaxed);
    uiLanguage.store(static_cast<std::uint32_t>(ReadUiLanguage()),
                     std::memory_order_relaxed);
}

void SaveSettings() {
    const auto path = SettingsPath();
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);

    WriteBool(L"reduced_charm_cost",
              reducedCharmCost.load(std::memory_order_relaxed));
    WriteBool(L"no_hit", noHit.load(std::memory_order_relaxed));
    WriteBool(L"zero_damage", zeroDamage.load(std::memory_order_relaxed));
    WriteBool(L"infinite_double_jump",
              infiniteDoubleJump.load(std::memory_order_relaxed));
    WriteBool(L"zero_energy_cost",
              zeroEnergyCost.load(std::memory_order_relaxed));
    WriteUInt(L"outgoing_damage_multiplier_index",
              outgoingDamageMultiplierIndex.load(std::memory_order_relaxed));
    WriteBool(L"ignore_wind", ignoreWind.load(std::memory_order_relaxed));
    WriteBool(L"ignore_ice", ignoreIce.load(std::memory_order_relaxed));
    WriteBool(L"force_self_awareness_hud",
              forceSelfAwarenessHud.load(std::memory_order_relaxed));
    WriteBool(L"force_analyzer_hud",
              forceAnalyzerHud.load(std::memory_order_relaxed));
    WriteBool(L"force_trinket_edit",
              forceTrinketEdit.load(std::memory_order_relaxed));
    WriteBool(L"live_map_reveal",
              liveMapReveal.load(std::memory_order_relaxed));
    WriteUInt(L"money_multiplier_index",
              moneyMultiplierIndex.load(std::memory_order_relaxed));
    WriteBool(L"overlay_visible",
              overlayVisible.load(std::memory_order_relaxed));
    const auto language = static_cast<UiLanguage>(
        uiLanguage.load(std::memory_order_relaxed));
    WriteString(L"ui", L"language", UiLanguageValue(language));
}

UiLanguage EffectiveUiLanguage() {
    const auto configured = static_cast<UiLanguage>(
        uiLanguage.load(std::memory_order_relaxed));
    if (configured == UiLanguage::SimplifiedChinese ||
        configured == UiLanguage::English) {
        return configured;
    }

    const LANGID language = GetUserDefaultUILanguage();
    return PRIMARYLANGID(language) == LANG_CHINESE
               ? UiLanguage::SimplifiedChinese
               : UiLanguage::English;
}

bool UseSimplifiedChinese() {
    return EffectiveUiLanguage() == UiLanguage::SimplifiedChinese;
}

} // namespace MioQol::Runtime
