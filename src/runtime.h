#pragma once

#include <Windows.h>

#include <atomic>
#include <cstdint>
#include <string>

namespace MioQol::Runtime {

enum class UiLanguage : std::uint32_t {
    Auto = 0,
    SimplifiedChinese = 1,
    English = 2,
};

extern HMODULE module;
extern std::atomic_bool running;
extern std::atomic_bool hooksReady;
extern std::atomic_bool reducedCharmCost;
extern std::atomic_bool noHit;
extern std::atomic_bool zeroDamage;
extern std::atomic_bool infiniteDoubleJump;
extern std::atomic_bool zeroEnergyCost;
extern std::atomic_uint32_t outgoingDamageMultiplierIndex;
extern std::atomic_bool ignoreWind;
extern std::atomic_bool ignoreIce;
extern std::atomic_bool forceSelfAwarenessHud;
extern std::atomic_bool forceAnalyzerHud;
extern std::atomic_bool forceTrinketEdit;
extern std::atomic_bool travelArrivalFix;
extern std::atomic_bool liveMapReveal;
extern std::atomic_uint32_t moneyMultiplierIndex;
extern std::atomic_bool overlayVisible;
extern std::atomic_uint32_t uiLanguage;

void SetModId(const char* id);
const char* ModId();

void Log(const char* message);
void Log(const std::string& message);

void AppendDiagnostic(const char* message);

// Ring buffer of the last actions, dumped into crash.log.
void Breadcrumb(const char* text);

// Crash-time game state dump: the writer formats lines and hands them to emit.
using CrashEmitFn = void (*)(const char* line);
using CrashStateWriterFn = void (*)(CrashEmitFn emit);
void SetCrashStateWriter(CrashStateWriterFn writer);

// Installs the unhandled-exception filter that writes crash.log.
void InstallCrashHandler();

void SetHookError(std::wstring message);
std::wstring HookError();

void LoadSettings();
void SaveSettings();

UiLanguage EffectiveUiLanguage();
bool UseSimplifiedChinese();

} // namespace MioQol::Runtime
