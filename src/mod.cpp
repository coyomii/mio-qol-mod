#include "game_hooks.h"
#include "runtime.h"

#include <Windows.h>

namespace {

DWORD WINAPI InitializeMod(void*) {
    MioQol::Runtime::InstallCrashHandler();
    MioQol::Runtime::LoadSettings();
    MioQol::GameHooks::Install();
    return 0;
}

} // namespace

extern "C" __declspec(dllexport) void ModInit(char* id) {
    if (const HWND console = GetConsoleWindow(); console != nullptr) {
        ShowWindow(console, SW_HIDE);
    }

    MioQol::Runtime::SetModId(id);
    MioQol::Runtime::Log("Initializing MIO QoL Mod 1.3.1.");

    HANDLE thread = CreateThread(nullptr, 0, InitializeMod, nullptr, 0, nullptr);
    if (thread != nullptr) {
        CloseHandle(thread);
    } else {
        MioQol::Runtime::SetHookError(
            L"Mod initialization thread creation failed.");
        MioQol::Runtime::Log("Failed to create initialization thread.");
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        MioQol::Runtime::module = module;
        MioQol::Runtime::running.store(true, std::memory_order_relaxed);
        DisableThreadLibraryCalls(module);
    } else if (reason == DLL_PROCESS_DETACH) {
        MioQol::Runtime::running.store(false, std::memory_order_relaxed);
    }
    return TRUE;
}
