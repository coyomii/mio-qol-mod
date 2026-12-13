#include "runtime.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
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
std::atomic_bool travelArrivalFix = true;
std::atomic_bool liveMapReveal = true;
std::atomic_uint32_t moneyMultiplierIndex = 0;
std::atomic_bool overlayVisible = true;
std::atomic_uint32_t uiLanguage =
    static_cast<std::uint32_t>(UiLanguage::Auto);

namespace {

std::string g_modId = "local.mio-qol";
std::mutex g_errorMutex;
std::wstring g_hookError;

// ---- crash reporting -------------------------------------------------
// Everything below runs while the process is dying: static storage and Win32
// calls only, no allocation, no C++ objects that need unwinding.
constexpr int kBreadcrumbCount = 12;
constexpr int kBreadcrumbSize = 96;
char g_breadcrumbs[kBreadcrumbCount][kBreadcrumbSize] = {};
std::atomic_uint32_t g_breadcrumbIndex{0};
MioQol::Runtime::CrashStateWriterFn g_crashStateWriter = nullptr;
LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = nullptr;
wchar_t g_crashLogPath[1024] = {};
char g_crashText[16384] = {};
std::size_t g_crashUsed = 0;

void CrashAppend(const char* format, ...) {
    if (g_crashUsed + 2 >= sizeof(g_crashText)) {
        return;
    }
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(g_crashText + g_crashUsed,
                                       sizeof(g_crashText) - g_crashUsed,
                                       format, args);
    va_end(args);
    if (written > 0) {
        g_crashUsed += static_cast<std::size_t>(written);
        if (g_crashUsed >= sizeof(g_crashText)) {
            g_crashUsed = sizeof(g_crashText) - 1;
        }
    }
}

void CrashEmitLine(const char* line) {
    if (line == nullptr) {
        return;
    }
    CrashAppend("  %s\n", line);
}

std::uintptr_t ModuleEnd(HMODULE module) {
    std::uintptr_t cursor = reinterpret_cast<std::uintptr_t>(module);
    MEMORY_BASIC_INFORMATION info{};
    for (int guard = 0; guard < 64; ++guard) {
        if (VirtualQuery(reinterpret_cast<const void*>(cursor), &info,
                         sizeof(info)) != sizeof(info)) {
            break;
        }
        if (info.AllocationBase != module) {
            break;
        }
        cursor += info.RegionSize;
    }
    return cursor;
}

const char* CrashModuleName(std::uintptr_t address, std::uintptr_t gameBase,
                            std::uintptr_t gameEnd, std::uintptr_t modBase,
                            std::uintptr_t modEnd, std::uintptr_t* outOffset) {
    if (address >= gameBase && address < gameEnd) {
        *outOffset = address - gameBase;
        return "mio.exe";
    }
    if (address >= modBase && address < modEnd) {
        *outOffset = address - modBase;
        return "mio-qol.dll";
    }
    return nullptr;
}

LONG WINAPI CrashFilter(EXCEPTION_POINTERS* info) {
    g_crashUsed = 0;
    g_crashText[0] = '\0';
    const EXCEPTION_RECORD* record = info != nullptr ? info->ExceptionRecord
                                                    : nullptr;
    const CONTEXT* context = info != nullptr ? info->ContextRecord : nullptr;
    const HMODULE gameModule = GetModuleHandleW(nullptr);
    const std::uintptr_t gameBase = reinterpret_cast<std::uintptr_t>(gameModule);
    const std::uintptr_t gameEnd = ModuleEnd(gameModule);
    const HMODULE modModule = MioQol::Runtime::module;
    const std::uintptr_t modBase = reinterpret_cast<std::uintptr_t>(modModule);
    const std::uintptr_t modEnd = ModuleEnd(modModule);

    CrashAppend("=== MIO QoL crash report pid=%lu ===\n",
                static_cast<unsigned long>(GetCurrentProcessId()));
    if (record == nullptr) {
        CrashAppend("no exception record\n");
    } else {
        std::uintptr_t offset = 0;
        const auto code = static_cast<unsigned long>(record->ExceptionCode);
        const auto address =
            reinterpret_cast<std::uintptr_t>(record->ExceptionAddress);
        const char* where = CrashModuleName(address, gameBase, gameEnd, modBase,
                                           modEnd, &offset);
        CrashAppend("code=0x%08lX addr=%p", code,
                    record->ExceptionAddress);
        if (where != nullptr) {
            CrashAppend(" (%s+0x%llX)", where,
                        static_cast<unsigned long long>(offset));
        }
        CrashAppend("\n");
        if (code == 0xC0000005UL && record->NumberParameters >= 2) {
            const unsigned long kind =
                static_cast<unsigned long>(record->ExceptionInformation[0]);
            const char* kindText = "read";
            if (kind == 1) {
                kindText = "write";
            } else if (kind == 8) {
                kindText = "execute";
            }
            CrashAppend("access=%s(%lu) target=%p\n", kindText, kind,
                        reinterpret_cast<void*>(record->ExceptionInformation[1]));
            MEMORY_BASIC_INFORMATION targetInfo{};
            if (VirtualQuery(reinterpret_cast<const void*>(
                                 record->ExceptionInformation[1]),
                             &targetInfo, sizeof(targetInfo)) ==
                sizeof(targetInfo)) {
                CrashAppend("target page state=0x%lX protect=0x%lX\n",
                            static_cast<unsigned long>(targetInfo.State),
                            static_cast<unsigned long>(targetInfo.Protect));
            } else {
                CrashAppend("target page not mapped\n");
            }
        }
        if (context != nullptr) {
            CrashAppend("rip=%p rsp=%p rbp=%p\n",
                        reinterpret_cast<void*>(context->Rip),
                        reinterpret_cast<void*>(context->Rsp),
                        reinterpret_cast<void*>(context->Rbp));
            CrashAppend("rax=%p rbx=%p rcx=%p rdx=%p\n",
                        reinterpret_cast<void*>(context->Rax),
                        reinterpret_cast<void*>(context->Rbx),
                        reinterpret_cast<void*>(context->Rcx),
                        reinterpret_cast<void*>(context->Rdx));
            CrashAppend("rsi=%p rdi=%p r8=%p r9=%p\n",
                        reinterpret_cast<void*>(context->Rsi),
                        reinterpret_cast<void*>(context->Rdi),
                        reinterpret_cast<void*>(context->R8),
                        reinterpret_cast<void*>(context->R9));
            CrashAppend("r12=%p r13=%p r14=%p r15=%p\n",
                        reinterpret_cast<void*>(context->R12),
                        reinterpret_cast<void*>(context->R13),
                        reinterpret_cast<void*>(context->R14),
                        reinterpret_cast<void*>(context->R15));
            CrashAppend("stack:");
            int emitted = 0;
            __try {
                const auto* stack =
                    reinterpret_cast<const std::uint64_t*>(context->Rsp);
                for (int index = 0; index < 512 && emitted < 24; ++index) {
                    std::uintptr_t slotOffset = 0;
                    const char* slotModule = CrashModuleName(
                        static_cast<std::uintptr_t>(stack[index]), gameBase,
                        gameEnd, modBase, modEnd, &slotOffset);
                    if (slotModule != nullptr) {
                        CrashAppend(" %s+0x%llX", slotModule,
                                    static_cast<unsigned long long>(slotOffset));
                        ++emitted;
                    }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                CrashAppend(" <unreadable>");
            }
            CrashAppend("\n");
        }
    }

    CrashAppend("breadcrumbs:\n");
    const std::uint32_t head =
        g_breadcrumbIndex.load(std::memory_order_relaxed);
    for (std::uint32_t step = 0; step < static_cast<std::uint32_t>(
                                          kBreadcrumbCount);
         ++step) {
        if (head == 0 || step >= head) {
            break;
        }
        const std::uint32_t index = head - 1 - step;
        const char* slot = g_breadcrumbs[index % kBreadcrumbCount];
        if (slot[0] != '\0') {
            CrashAppend("  [%u] %s\n", index, slot);
        }
    }

    if (g_crashStateWriter != nullptr) {
        CrashAppend("game state:\n");
        g_crashStateWriter(&CrashEmitLine);
    }

    HANDLE file = CreateFileW(g_crashLogPath, FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        CrashAppend("=== end of report ===\n\n");
        WriteFile(file, g_crashText, static_cast<DWORD>(g_crashUsed), &written,
                  nullptr);
        CloseHandle(file);
    }
    if (g_previousFilter != nullptr) {
        return g_previousFilter(info);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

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
void Breadcrumb(const char* text) {
    if (text == nullptr) {
        return;
    }
    const std::uint32_t index =
        g_breadcrumbIndex.fetch_add(1, std::memory_order_relaxed);
    std::snprintf(g_breadcrumbs[index % kBreadcrumbCount], kBreadcrumbSize,
                  "%s", text);
}

void SetCrashStateWriter(CrashStateWriterFn writer) {
    g_crashStateWriter = writer;
}

std::atomic_int g_vehReports{0};

LONG CALLBACK VectoredCrashFilter(EXCEPTION_POINTERS* info) {
    if (info == nullptr || info->ExceptionRecord == nullptr) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if (code != 0xC0000005UL && code != 0xC000001DUL &&
        code != 0xC00000FDUL) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    // The game's crashpad handler usually owns the crash and runs before the
    // unhandled filter, so record first-chance access violations here. Keep it
    // bounded: some engines use guard-page style probes.
    if (g_vehReports.fetch_add(1, std::memory_order_relaxed) >= 3) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    CrashFilter(info);
    return EXCEPTION_CONTINUE_SEARCH;
}

void InstallCrashHandler() {
    const std::wstring path =
        (SettingsPath().parent_path() / L"crash.log").wstring();
    std::wcsncpy(g_crashLogPath, path.c_str(),
                 (sizeof(g_crashLogPath) / sizeof(g_crashLogPath[0])) - 1);
    if (g_previousFilter == nullptr) {
        g_previousFilter = SetUnhandledExceptionFilter(CrashFilter);
        AddVectoredExceptionHandler(1, VectoredCrashFilter);
    }
}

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
    travelArrivalFix.store(ReadBool(L"travel_arrival_fix", true),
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
    WriteBool(L"travel_arrival_fix",
              travelArrivalFix.load(std::memory_order_relaxed));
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
