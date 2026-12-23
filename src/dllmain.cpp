#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "../../gtmf_mod_manager/sdk/gtmf_plugin_api.h"
#include "qol/qol_runtime.h"

extern "C" __declspec(dllexport) void __cdecl gtmf_plugin_init(const GtmfPluginLoaderInfoV1* info) {
    gtmf::qol_runtime::start(info);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
    } else if (reason == DLL_PROCESS_DETACH) {
        gtmf::qol_runtime::stop();
    }
    return TRUE;
}
