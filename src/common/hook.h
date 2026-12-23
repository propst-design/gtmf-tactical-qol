#pragma once
#include <cstdint>
#include <cstddef>

namespace gtmf::hook {

struct InlineHook {
    void*   target = nullptr;
    void*   trampoline = nullptr;
    uint8_t orig_bytes[32] = {};
    size_t  stolen_len = 0;
    bool    installed = false;
    bool    chained = false;
    void*   chained_prev = nullptr;
    void*   chained_detour = nullptr;
};

// Installs a 14-byte x64 absolute detour (FF 25 00 00 00 00 <addr64>) at `target`,
// OR chains onto an existing 14-byte absolute detour if another standalone mod already
// patched `target` with `FF 25 00 00 00 00 <prev>`.
// When not chained, verifies `expected_prologue` (if non-null) before patching.
bool install_inline_or_chain(InlineHook& h, void* target, void* detour, size_t stolen_len,
                             const uint8_t* expected_prologue = nullptr, size_t expected_len = 0);

void remove_inline(InlineHook& h);

struct IatHook {
    void*  mod = nullptr;
    void** slot = nullptr;
    void*  orig = nullptr;
    void*  detour = nullptr;
    bool   installed = false;
};

// Patches a PE64 IAT entry in `mod` for `target_dll!target_fn` (idempotent, chains cleanly).
bool install_iat_hook(IatHook& h, void* mod, const char* target_dll, const char* target_fn, void* detour);
void remove_iat_hook(IatHook& h);

} // namespace gtmf::hook
