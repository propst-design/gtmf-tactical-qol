#include "hook.h"
#include "log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstring>

namespace gtmf::hook {

namespace {

void write_abs_jmp14(uint8_t* dst, void* target_addr) {
    dst[0] = 0xFF;
    dst[1] = 0x25;
    dst[2] = 0x00;
    dst[3] = 0x00;
    dst[4] = 0x00;
    dst[5] = 0x00;
    uint64_t addr = reinterpret_cast<uint64_t>(target_addr);
    memcpy(dst + 6, &addr, 8);
}

bool is_abs_jmp14(const uint8_t* p) {
    return p[0] == 0xFF && p[1] == 0x25 && p[2] == 0x00 && p[3] == 0x00 && p[4] == 0x00 && p[5] == 0x00;
}

} // namespace

bool install_inline_or_chain(InlineHook& h, void* target, void* detour, size_t stolen_len,
                             const uint8_t* expected_prologue, size_t expected_len) {
    if (h.installed) return true;
    if (!target || !detour || stolen_len < 14 || stolen_len > sizeof(h.orig_bytes)) {
        LOG_ERROR("install_inline_or_chain: invalid args target=%p detour=%p len=%zu", target, detour, stolen_len);
        return false;
    }

    auto* dst = static_cast<uint8_t*>(target);

    // Case 1: Already hooked with FF 25 00 00 00 00 <prev> by another standalone mod (e.g. winmm.dll)
    if (is_abs_jmp14(dst)) {
        void* prev = nullptr;
        memcpy(&prev, dst + 6, sizeof(prev));
        if (!prev) {
            LOG_ERROR("install_inline_or_chain: chained target=%p has null detour pointer", target);
            return false;
        }
        DWORD old_prot = 0;
        if (!VirtualProtect(dst + 6, sizeof(void*), PAGE_EXECUTE_READWRITE, &old_prot)) {
            LOG_ERROR("install_inline_or_chain: VirtualProtect (chain) failed (%lu)", GetLastError());
            return false;
        }
        uint64_t addr = reinterpret_cast<uint64_t>(detour);
        memcpy(dst + 6, &addr, sizeof(addr));
        DWORD dummy = 0;
        VirtualProtect(dst + 6, sizeof(void*), old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), dst, 14);

        h.target         = target;
        h.trampoline     = prev;
        h.stolen_len     = 14;
        h.installed      = true;
        h.chained        = true;
        h.chained_prev   = prev;
        h.chained_detour = detour;
        return true;
    }

    // Case 2: Fresh target — verify prologue if requested
    if (expected_prologue && expected_len > 0) {
        if (memcmp(dst, expected_prologue, expected_len) != 0) {
            LOG_WARN("install_inline_or_chain: prologue mismatch at %p", target);
            return false;
        }
    }

    uint8_t* tramp = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!tramp) {
        LOG_ERROR("install_inline_or_chain: VirtualAlloc failed (%lu)", GetLastError());
        return false;
    }

    memcpy(h.orig_bytes, dst, stolen_len);
    memcpy(tramp, dst, stolen_len);
    write_abs_jmp14(tramp + stolen_len, dst + stolen_len);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);

    DWORD old_prot = 0;
    if (!VirtualProtect(dst, stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        LOG_ERROR("install_inline_or_chain: VirtualProtect failed (%lu)", GetLastError());
        VirtualFree(tramp, 0, MEM_RELEASE);
        return false;
    }

    write_abs_jmp14(dst, detour);
    for (size_t i = 14; i < stolen_len; ++i) {
        dst[i] = 0x90;
    }

    DWORD dummy = 0;
    VirtualProtect(dst, stolen_len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), dst, stolen_len);

    h.target         = target;
    h.trampoline     = tramp;
    h.stolen_len     = stolen_len;
    h.installed      = true;
    h.chained        = false;
    h.chained_prev   = nullptr;
    h.chained_detour = nullptr;
    return true;
}

void remove_inline(InlineHook& h) {
    if (!h.installed || !h.target) return;
    auto* dst = static_cast<uint8_t*>(h.target);

    if (h.chained) {
        if (is_abs_jmp14(dst)) {
            void* cur = nullptr;
            memcpy(&cur, dst + 6, sizeof(cur));
            if (cur == h.chained_detour) {
                DWORD old_prot = 0;
                if (VirtualProtect(dst + 6, sizeof(void*), PAGE_EXECUTE_READWRITE, &old_prot)) {
                    uint64_t prev = reinterpret_cast<uint64_t>(h.chained_prev);
                    memcpy(dst + 6, &prev, sizeof(prev));
                    DWORD dummy = 0;
                    VirtualProtect(dst + 6, sizeof(void*), old_prot, &dummy);
                    FlushInstructionCache(GetCurrentProcess(), dst, 14);
                }
            }
        }
        h.trampoline = nullptr;
        h.chained = false;
        h.chained_prev = nullptr;
        h.chained_detour = nullptr;
        h.installed = false;
        return;
    }

    DWORD old_prot = 0;
    if (VirtualProtect(dst, h.stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        memcpy(dst, h.orig_bytes, h.stolen_len);
        DWORD dummy = 0;
        VirtualProtect(dst, h.stolen_len, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), dst, h.stolen_len);
    }
    if (h.trampoline) {
        VirtualFree(h.trampoline, 0, MEM_RELEASE);
        h.trampoline = nullptr;
    }
    h.installed = false;
}

bool install_iat_hook(IatHook& h, void* mod_ptr, const char* target_dll, const char* target_fn, void* detour) {
    if (h.installed) return true;
    if (!mod_ptr || !target_dll || !target_fn || !detour) return false;

    auto base = reinterpret_cast<uintptr_t>(mod_ptr);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0 || dir.Size == 0) return false;

    auto* imp = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; imp->Name != 0; ++imp) {
        const char* dll_name = reinterpret_cast<const char*>(base + imp->Name);
        if (_stricmp(dll_name, target_dll) != 0) continue;

        auto* orig_thunk = reinterpret_cast<const IMAGE_THUNK_DATA64*>(
            base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        auto* iat_thunk = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + imp->FirstThunk);

        for (; orig_thunk->u1.AddressOfData != 0; ++orig_thunk, ++iat_thunk) {
            if (IMAGE_SNAP_BY_ORDINAL64(orig_thunk->u1.Ordinal)) continue;
            auto* ibn = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + orig_thunk->u1.AddressOfData);
            if (strcmp(ibn->Name, target_fn) != 0) continue;

            void** slot = reinterpret_cast<void**>(&iat_thunk->u1.Function);
            if (*slot == detour) {
                h.mod = mod_ptr;
                h.slot = slot;
                h.detour = detour;
                h.installed = true;
                return true;
            }
            DWORD old_prot = 0;
            if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_prot)) {
                LOG_ERROR("install_iat_hook: VirtualProtect failed for %s!%s (%lu)", target_dll, target_fn, GetLastError());
                return false;
            }
            h.orig = *slot;
            *slot = detour;
            DWORD dummy = 0;
            VirtualProtect(slot, sizeof(void*), old_prot, &dummy);

            h.mod = mod_ptr;
            h.slot = slot;
            h.detour = detour;
            h.installed = true;
            return true;
        }
    }
    return false;
}

void remove_iat_hook(IatHook& h) {
    if (!h.installed || !h.slot) return;
    if (*h.slot == h.detour) {
        DWORD old_prot = 0;
        if (VirtualProtect(h.slot, sizeof(void*), PAGE_READWRITE, &old_prot)) {
            *h.slot = h.orig;
            DWORD dummy = 0;
            VirtualProtect(h.slot, sizeof(void*), old_prot, &dummy);
        }
    }
    h.installed = false;
    h.slot = nullptr;
    h.orig = nullptr;
    h.detour = nullptr;
    h.mod = nullptr;
}

} // namespace gtmf::hook
