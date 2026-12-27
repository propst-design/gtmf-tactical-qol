#include "qol_engine.h"
#include "qol_ui_layout.h"
#include "../common/log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>

namespace gtmf::qol {

namespace {

// Verified GRAVITECH3 (Dec 27 2026 build) i_intereff / subsystem offsets
constexpr size_t INTERF_OFF_CAMERA    = 0x1F8; // i_camera*
constexpr size_t INTERF_OFF_GAMECAM   = 0x228; // i_gamecam*
constexpr size_t INTERF_OFF_MAPEFF    = 0x258; // i_mapeff*
constexpr size_t INTERF_OFF_SELECT    = 0x270; // i_select*
constexpr size_t INTERF_OFF_DIVISIONS = 0x290; // i_divisions*
constexpr size_t INTERF_OFF_LANDBASE  = 0x2A0; // i_landbase*
constexpr size_t INTERF_OFF_TRENCHER  = 0x2A8; // i_trencher*
constexpr size_t INTERF_OFF_GAMESPEC  = 0x2B8; // i_gamespec*
constexpr size_t INTERF_OFF_BINOC     = 0xE80; // uint32_t binoc mode (0=off, 1/2=active)

constexpr size_t TRENCHER_OFF_GAMESPEC  = 0x1D8;
constexpr size_t TRENCHER_OFF_GRID_INV  = 0x170;
constexpr size_t TRENCHER_OFF_GRID_OFF  = 0x180;
constexpr size_t TRENCHER_OFF_GRID_MAX  = 0x190;
constexpr size_t TRENCHER_OFF_GRID_BASE = 0x340;
constexpr size_t TRENCHER_OFF_DISABLED  = 0x254A8; // 0x25428 before the Dec 27 2026 build

constexpr size_t DIVUNIT_OFF_VEH        = 0x40;
constexpr size_t DIVUNIT_OFF_SIDE       = 0x60;
constexpr size_t DIVUNIT_OFF_TR_TYPE    = 0x390;
constexpr size_t DIVUNIT_OFF_FLAGS      = 0x3A8;
constexpr size_t DIVUNIT_OFF_VEH_ALT    = 0x3B0;
constexpr size_t DIVUNIT_OFF_PARENT_H   = 0x2A80;
constexpr size_t TECHN_OFF_VIS_TIMER    = 0x75C; // float written by i_visman via vt[0x398] (adv_game!0x19FAAC)

constexpr size_t GAMECAM_OFF_YAW      = 0x1F0;
constexpr size_t GAMECAM_OFF_PITCH    = 0x1F4;
constexpr size_t GAMECAM_OFF_GROUND   = 0x200; // float[4]
constexpr size_t GAMECAM_OFF_VEL1     = 0x190; // float[4] (0x190..0x1BF = 3x vec4)
constexpr size_t GAMECAM_OFF_VEL2     = 0x230; // float[4] (0x230..0x24F = 2x vec4)
constexpr size_t GAMECAM_OFF_HEIGHT   = 0x3DC;
constexpr size_t GAMECAM_OFF_MODE433  = 0x433;
constexpr size_t GAMECAM_OFF_FLAG450  = 0x450;
constexpr size_t GAMECAM_OFF_FLAG4A8  = 0x4A8;

constexpr int   kLosSampleCount   = 48;
constexpr int   kRingSegments     = 48;

std::mutex g_mtx;
QolConfig  g_cfg;
std::string g_ini_path;

std::atomic<bool> g_cover_on{false};
std::atomic<bool> g_natural_on{true};
std::atomic<bool> g_range_on{false};
std::atomic<bool> g_rings_on{true};
std::atomic<bool> g_panel_open{false};
std::atomic<bool> g_cam_pins_on{true};
std::atomic<bool> g_toolbar_collapsed{false};
std::atomic<int>  g_toolbar_x_permil{-1};
std::atomic<int>  g_toolbar_y_permil{-1};
std::atomic<bool> g_show_toolbar{true};
std::atomic<bool> g_master_enabled{true};
std::atomic<bool> g_comms_on{false};
std::atomic<bool> g_optics_on{true};
std::atomic<int>  g_optics_style{-1};
std::atomic<bool> g_optics_night_glow{false};
std::atomic<int>  g_ring_preset{0};
int               g_rings_cached_preset = -1;
std::atomic<bool> g_cmd_view_on{false};
std::atomic<bool> g_cmd_strict{false};
std::atomic<bool> g_feed_on{true};

std::atomic<float> g_screen_w{1280.0f};
std::atomic<float> g_screen_h{720.0f};
std::atomic<HWND>  g_last_hwnd{nullptr};
std::atomic<bool>  g_last_menu_open{false};
std::atomic<bool>  g_last_focused{false};
std::atomic<bool>  g_ui_mouse_held{false};

struct UiMouseEvent {
    float x = 0.0f;
    float y = 0.0f;
    bool  right_click = false;
    bool  is_down     = true;
};
std::deque<UiMouseEvent> g_mouse_queue;

bool  g_drag_pending = false;
bool  g_drag_active  = false;
float g_drag_start_x = 0.0f;
float g_drag_start_y = 0.0f;
float g_drag_grab_x  = 0.0f;
float g_drag_grab_y  = 0.0f;

BattleFeedTracker         g_feed_tracker;
std::vector<CommLinkEdge> g_cached_comm_links;
std::vector<WorldPt>      g_cached_hq_pos;
std::vector<Vec2XZ>       g_cached_friendly_xz;
uint64_t                  g_last_unit_poll_ms = 0;
uint32_t                  g_player_side = 0;
bool                      g_logged_player_side = false;

CameraBookmark g_prev_jump_cam;
bool           g_has_prev_jump_cam = false;
uint64_t       g_last_alert_jump_ms = 0;
size_t         g_alert_cycle_idx = 0;
size_t         g_hq_hop_idx = 0;

// Edge-triggered hotkey previous states
bool g_prev_c = false;
bool g_prev_r = false;
bool g_prev_g = false;
bool g_prev_q = false;
bool g_prev_l = false;
bool g_prev_f = false;
bool g_prev_m = false;
bool g_prev_o = false;
bool g_prev_j = false;
bool g_prev_n = false;
bool g_prev_b = false;
bool g_prev_h = false;
bool g_prev_num[4] = {};

CameraBookmark g_bookmarks[4];
std::string    g_toast_text;
bool           g_toast_warn = false;
uint64_t       g_toast_ms   = 0;

// Cached terrain-draped range rings (rebuilt only when selected unit moves > 1.5m)
bool                   g_rings_cached_valid = false;
float                  g_rings_cached_pos[3] = {};
std::vector<RangeRing> g_rings_cached;

// Latest double-buffered snapshot for D3D11 PrePresent
QolRenderSnapshot g_snap;

// Edge-triggered hotkey previous states (moved above)

void set_toast(const std::string& text, bool warn) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_toast_text = text;
    g_toast_warn = warn;
    g_toast_ms   = GetTickCount64();
}

float read_ini_float(const char* sec, const char* key, float def_val, const char* path) {
    char buf[64]{};
    char def_buf[64]{};
    snprintf(def_buf, sizeof(def_buf), "%.4f", def_val);
    GetPrivateProfileStringA(sec, key, def_buf, buf, sizeof(buf), path);
    float v = static_cast<float>(atof(buf));
    return std::isfinite(v) ? v : def_val;
}

void save_preferences() {
    std::string path;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        path = g_ini_path;
    }
    if (path.empty()) return;

    auto write_int = [&](const char* sec, const char* key, int val) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d", val);
        WritePrivateProfileStringA(sec, key, buf, path.c_str());
    };
    write_int("general", "toolbar_collapsed", g_toolbar_collapsed.load() ? 1 : 0);
    write_int("general", "toolbar_x", g_toolbar_x_permil.load());
    write_int("general", "toolbar_y", g_toolbar_y_permil.load());
    write_int("cover", "show_natural_cover", g_natural_on.load() ? 1 : 0);
    write_int("rangefinder", "show_range_rings", g_rings_on.load() ? 1 : 0);
    write_int("bookmarks", "show_world_markers", g_cam_pins_on.load() ? 1 : 0);
    write_int("optics", "enabled_on_start", g_optics_on.load() ? 1 : 0);
    write_int("optics", "style", g_optics_style.load());
    write_int("optics", "night_glow", g_optics_night_glow.load() ? 1 : 0);
    write_int("commander_view", "strict_on_start", g_cmd_strict.load() ? 1 : 0);
    write_int("feed", "enabled_on_start", g_feed_on.load() ? 1 : 0);
}

// =========================================================================
// SEH-guarded plain-C engine interop helpers (zero C++ unwind objects!)
// =========================================================================

static bool seh_read_camera_and_map(void* intereff, float out_vp[16], float out_eye[3], bool* out_map_open) {
    __try {
        if (!intereff) return false;
        auto base = reinterpret_cast<uintptr_t>(intereff);
        void* cam = *reinterpret_cast<void**>(base + INTERF_OFF_CAMERA);
        if (!cam) return false;
        auto cam_vt = *reinterpret_cast<void***>(cam);
        using GetVec_t = const float*(__fastcall*)(void*);
        auto get_eye = reinterpret_cast<GetVec_t>(cam_vt[0x28 / 8]);
        auto get_vp  = reinterpret_cast<GetVec_t>(cam_vt[0x90 / 8]);
        const float* eye = get_eye(cam);
        const float* vp  = get_vp(cam);
        if (!eye || !vp) return false;
        memcpy(out_eye, eye, 3 * sizeof(float));
        memcpy(out_vp, vp, 16 * sizeof(float));

        *out_map_open = false;
        void* mapeff = *reinterpret_cast<void**>(base + INTERF_OFF_MAPEFF);
        if (mapeff) {
            auto map_vt = *reinterpret_cast<void***>(mapeff);
            using IsMap_t = uint8_t(__fastcall*)(void*);
            auto is_map = reinterpret_cast<IsMap_t>(map_vt[0x20 / 8]);
            *out_map_open = (is_map(mapeff) != 0);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool seh_get_ground_height(void* intereff, float wx, float wz, float* out_y) {
    __try {
        if (!intereff || !out_y) return false;
        void* land = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_LANDBASE);
        if (!land) return false;
        auto vt = *reinterpret_cast<void***>(land);
        using GetH_t = float(__fastcall*)(void*, const float*);
        auto get_h = reinterpret_cast<GetH_t>(vt[0xB0 / 8]);
        alignas(16) float pt[4] = {wx, 0.0f, wz, 0.0f};
        float y = get_h(land, pt);
        if (!std::isfinite(y)) return false;
        *out_y = y;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool raycast_ndc_to_terrain(void* intereff, const float vp[16], const float inv_vp[16],
                                   const float eye[3], float ndc_x, float ndc_y, float out_hit[3]) {
    auto unproj = [&](float nz, float p[3]) -> bool {
        float x = ndc_x*inv_vp[0] + ndc_y*inv_vp[4] + nz*inv_vp[8]  + inv_vp[12];
        float y = ndc_x*inv_vp[1] + ndc_y*inv_vp[5] + nz*inv_vp[9]  + inv_vp[13];
        float z = ndc_x*inv_vp[2] + ndc_y*inv_vp[6] + nz*inv_vp[10] + inv_vp[14];
        float w = ndc_x*inv_vp[3] + ndc_y*inv_vp[7] + nz*inv_vp[11] + inv_vp[15];
        if (fabsf(w) < 1e-8f) return false;
        p[0] = x / w; p[1] = y / w; p[2] = z / w;
        return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
    };
    float pa[3], pb[3];
    if (!unproj(0.05f, pa) || !unproj(0.95f, pb)) return false;

    auto clip_w = [&](const float p[3]) -> float {
        return p[0]*vp[3] + p[1]*vp[7] + p[2]*vp[11] + vp[15];
    };
    float cwa = clip_w(pa), cwb = clip_w(pb);
    bool swap_ab = false;
    if (fabsf(cwb - cwa) > 1e-3f) {
        if (cwb < cwa) swap_ab = true;
    } else {
        if (pa[1] < pb[1]) swap_ab = true;
    }
    const float* p0 = swap_ab ? pb : pa;
    const float* p1 = swap_ab ? pa : pb;

    float dx = p1[0] - p0[0], dy = p1[1] - p0[1], dz = p1[2] - p0[2];
    float len = sqrtf(dx*dx + dy*dy + dz*dz);
    if (len < 1e-4f) return false;
    dx /= len; dy /= len; dz /= len;

    float orig[3] = {p0[0], p0[1], p0[2]};
    if (fabsf(cwb - cwa) > 1e-3f) {
        orig[0] = eye[0]; orig[1] = eye[1]; orig[2] = eye[2];
    }

    float prev_t = 0.0f;
    float prev_diff = 1.0f;
    float t = 1.0f;
    for (int i = 0; i < 96 && t <= 8000.0f; ++i) {
        float wx = orig[0] + dx * t;
        float wy = orig[1] + dy * t;
        float wz = orig[2] + dz * t;
        float gy = 0.0f;
        if (!seh_get_ground_height(intereff, wx, wz, &gy)) return false;
        float diff = wy - gy;
        if (i > 0 && diff <= 0.0f && prev_diff >= 0.0f) {
            float lo = prev_t, hi = t;
            for (int b = 0; b < 12; ++b) {
                float mid = 0.5f * (lo + hi);
                float mx = orig[0] + dx * mid;
                float my = orig[1] + dy * mid;
                float mz = orig[2] + dz * mid;
                float mgy = gy;
                seh_get_ground_height(intereff, mx, mz, &mgy);
                if (my - mgy > 0.0f) lo = mid; else hi = mid;
            }
            float ht = 0.5f * (lo + hi);
            out_hit[0] = orig[0] + dx * ht;
            out_hit[2] = orig[2] + dz * ht;
            float final_gy = orig[1] + dy * ht;
            seh_get_ground_height(intereff, out_hit[0], out_hit[2], &final_gy);
            out_hit[1] = final_gy;
            return true;
        }
        prev_t = t;
        prev_diff = diff;
        t += (t < 100.0f) ? 8.0f : (t < 600.0f ? 25.0f : 90.0f);
    }
    return false;
}

static bool seh_query_primary_selected_unit(void* intereff, float out_pos[3], bool* out_is_vehicle,
                                            float out_dir[3] = nullptr, bool* out_has_dir = nullptr) {
    __try {
        if (out_has_dir) *out_has_dir = false;
        if (!intereff || !out_pos || !out_is_vehicle) return false;
        auto base = reinterpret_cast<uintptr_t>(intereff);
        void* sel  = *reinterpret_cast<void**>(base + INTERF_OFF_SELECT);
        void* divs = *reinterpret_cast<void**>(base + INTERF_OFF_DIVISIONS);
        if (!sel || !divs) return false;

        auto svt = *reinterpret_cast<void***>(sel);
        using GetArr_t = void*(__fastcall*)(void*);
        using GetDivHandle_t = uint32_t(__fastcall*)(void*);

        uint32_t unit_handle = 0;

        // 1. i_select->vt[0x100]() -> selected i_object* array
        auto get_objs = reinterpret_cast<GetArr_t>(svt[0x100 / 8]);
        void* oarr = get_objs(sel);
        if (oarr) {
            void* const* ptrs = *reinterpret_cast<void* const* const*>(oarr);
            uint32_t cnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(oarr) + 0x0C);
            if (ptrs && cnt > 0 && cnt < 4096 && ptrs[0]) {
                auto ovt = *reinterpret_cast<void***>(ptrs[0]);
                unit_handle = reinterpret_cast<GetDivHandle_t>(ovt[0x2A0 / 8])(ptrs[0]) & ~0x1Fu;
            }
        }
        // 2. Fallback: i_select->vt[0xF8]() -> handles array
        if (!unit_handle) {
            auto get_handles = reinterpret_cast<GetArr_t>(svt[0xF8 / 8]);
            void* harr = get_handles(sel);
            if (harr) {
                const uint32_t* hptr = *reinterpret_cast<const uint32_t* const*>(harr);
                uint32_t hcnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(harr) + 0x0C);
                if (hptr && hcnt > 0 && hcnt < 4096) unit_handle = hptr[0] & ~0x1Fu;
            }
        }
        // 3. Fallback: primary selected object i_select->vt[0x48]()
        if (!unit_handle) {
            auto get_one = reinterpret_cast<GetArr_t>(svt[0x48 / 8]);
            void* obj = get_one(sel);
            if (obj) {
                auto ovt = *reinterpret_cast<void***>(obj);
                unit_handle = reinterpret_cast<GetDivHandle_t>(ovt[0x2A0 / 8])(obj) & ~0x1Fu;
            }
        }
        if (!unit_handle) return false;

        auto dvt = *reinterpret_cast<void***>(divs);
        using GetDivUnit_t = uint8_t*(__fastcall*)(void*, uint32_t);
        uint8_t* du = reinterpret_cast<GetDivUnit_t>(dvt[0x58 / 8])(divs, unit_handle);
        if (!du) return false;

        using GetPos_t  = const float*(__fastcall*)(void*);
        using IsAlive_t = uint8_t(__fastcall*)(void*);

        void* veh = *reinterpret_cast<void**>(du + 0x40);
        if (!veh) veh = *reinterpret_cast<void**>(du + 0x3B0);
        if (veh) {
            auto vvt = *reinterpret_cast<void***>(veh);
            if (reinterpret_cast<IsAlive_t>(vvt[0xD0 / 8])(veh)) {
                const float* p = reinterpret_cast<GetPos_t>(vvt[0x58 / 8])(veh);
                if (p && std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2])) {
                    out_pos[0] = p[0];
                    out_pos[1] = p[1];
                    out_pos[2] = p[2];
                    *out_is_vehicle = true;
                    if (out_dir && out_has_dir) {
                        const float* d = reinterpret_cast<GetPos_t>(vvt[0x48 / 8])(veh);
                        if (d && std::isfinite(d[0]) && std::isfinite(d[2])) {
                            float fl = sqrtf(d[0] * d[0] + d[2] * d[2]);
                            if (fl > 1e-4f) {
                                out_dir[0] = d[0] / fl;
                                out_dir[1] = 0.0f;
                                out_dir[2] = d[2] / fl;
                                *out_has_dir = true;
                            }
                        }
                    }
                    return true;
                }
            }
        }

        // Infantry squad centroid
        using GetMembers_t = void*(__fastcall*)(void*, uint32_t, uint32_t, uint32_t);
        void* marr = reinterpret_cast<GetMembers_t>(dvt[0x60 / 8])(divs, unit_handle, 1, 0);
        if (!marr) return false;
        void* const* ptrs = *reinterpret_cast<void* const* const*>(marr);
        uint32_t cnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(marr) + 0x0C);
        if (!ptrs || cnt == 0 || cnt > 256) return false;

        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        uint32_t live = 0;
        for (uint32_t i = 0; i < cnt; ++i) {
            void* s = ptrs[i];
            if (!s) continue;
            auto svt2 = *reinterpret_cast<void***>(s);
            if (!reinterpret_cast<IsAlive_t>(svt2[0xD0 / 8])(s)) continue;
            const float* p = reinterpret_cast<GetPos_t>(svt2[0x58 / 8])(s);
            if (!p || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
            sx += p[0]; sy += p[1]; sz += p[2];
            live++;
        }
        if (live == 0) return false;
        float inv = 1.0f / static_cast<float>(live);
        out_pos[0] = sx * inv;
        out_pos[1] = sy * inv;
        out_pos[2] = sz * inv;
        *out_is_vehicle = false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static uint32_t seh_collect_raw_cover_slots(void* intereff, float wx, float wz, float radius_m,
                                            bool include_natural, CoverSlot* out_buf, uint32_t cap) {
    __try {
        if (!intereff || !out_buf || cap == 0) return 0;
        void* tr = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_TRENCHER);
        if (!tr) return 0;
        const uintptr_t base = reinterpret_cast<uintptr_t>(tr);
        if (*reinterpret_cast<const uint8_t*>(base + TRENCHER_OFF_DISABLED)) return 0;

        const float* inv_sz = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_INV);
        const float* off    = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_OFF);
        const float* max_c  = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_MAX);

        if (!std::isfinite(inv_sz[0]) || !std::isfinite(inv_sz[2]) || inv_sz[0] <= 0.0f || inv_sz[2] <= 0.0f)
            return 0;

        float fx0 = (wx - radius_m + off[0]) * inv_sz[0];
        float fx1 = (wx + radius_m + off[0]) * inv_sz[0];
        float fz0 = (wz - radius_m + off[2]) * inv_sz[2];
        float fz1 = (wz + radius_m + off[2]) * inv_sz[2];

        int gx0 = (std::max)(0, (std::min)(47, static_cast<int>(floorf(fx0))));
        int gx1 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((std::min)(fx1, max_c[0])))));
        int gz0 = (std::max)(0, (std::min)(47, static_cast<int>(floorf(fz0))));
        int gz1 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((std::min)(fz1, max_c[2])))));

        uint32_t out_n = 0;
        for (int gz = gz0; gz <= gz1 && out_n < cap; ++gz) {
            for (int gx = gx0; gx <= gx1 && out_n < cap; ++gx) {
                uint32_t bucket = static_cast<uint32_t>(gz * 48 + gx);
                const uintptr_t baddr = base + TRENCHER_OFF_GRID_BASE + static_cast<size_t>(bucket) * 0x40;
                const uint8_t* slots = *reinterpret_cast<const uint8_t* const*>(baddr + 0x00);
                uint32_t count = *reinterpret_cast<const uint32_t*>(baddr + 0x0C);
                if (!slots || count == 0 || count > 4096) continue;

                for (uint32_t i = 0; i < count && out_n < cap; ++i) {
                    const uint8_t* s = slots + static_cast<size_t>(i) * 0x70;
                    uint32_t sflags  = *reinterpret_cast<const uint32_t*>(s + 0x68);
                    uint32_t obj_id  = *reinterpret_cast<const uint32_t*>(s + 0x54);
                    float    prio    = *reinterpret_cast<const float*>(s + 0x60);
                    float    is_omni = *reinterpret_cast<const float*>(s + 0x4C);

                    CoverTier tier = CoverTier::Natural;
                    if (!classify_cover_slot(sflags, obj_id, prio, is_omni, &tier)) continue;
                    if (!include_natural && tier == CoverTier::Natural) continue;

                    const float* sp = reinterpret_cast<const float*>(s + 0x00);
                    if (!std::isfinite(sp[0]) || !std::isfinite(sp[1]) || !std::isfinite(sp[2])) continue;

                    CoverSlot cs{};
                    cs.x       = sp[0];
                    cs.y       = sp[1];
                    cs.z       = sp[2];
                    cs.prio    = prio;
                    cs.tier    = tier;
                    cs.is_omni = (is_omni > 0.5f);
                    if (!cs.is_omni) {
                        const float* sdir = reinterpret_cast<const float*>(s + 0x40);
                        if (std::isfinite(sdir[0]) && std::isfinite(sdir[2])) {
                            float len = sqrtf(sdir[0] * sdir[0] + sdir[2] * sdir[2]);
                            if (len > 0.1f) {
                                cs.dir_x   = sdir[0] / len;
                                cs.dir_z   = sdir[2] / len;
                                cs.has_dir = true;
                            }
                        }
                    }
                    out_buf[out_n++] = cs;
                }
            }
        }
        return out_n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static uint32_t seh_collect_building_obstacles(void* intereff, float x0, float z0, float x1, float z1,
                                               LosObstacle* out_buf, uint32_t cap) {
    __try {
        if (!intereff || !out_buf || cap == 0) return 0;
        void* tr = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_TRENCHER);
        if (!tr) return 0;
        const uintptr_t base = reinterpret_cast<uintptr_t>(tr);
        if (*reinterpret_cast<const uint8_t*>(base + TRENCHER_OFF_DISABLED)) return 0;

        const float* inv_sz = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_INV);
        const float* off    = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_OFF);
        const float* max_c  = reinterpret_cast<const float*>(base + TRENCHER_OFF_GRID_MAX);

        if (!std::isfinite(inv_sz[0]) || !std::isfinite(inv_sz[2]) || inv_sz[0] <= 0.0f || inv_sz[2] <= 0.0f)
            return 0;

        float min_x = (std::min)(x0, x1) - 12.0f;
        float max_x = (std::max)(x0, x1) + 12.0f;
        float min_z = (std::min)(z0, z1) - 12.0f;
        float max_z = (std::max)(z0, z1) + 12.0f;

        int gx0 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((min_x + off[0]) * inv_sz[0]))));
        int gx1 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((std::min)((max_x + off[0]) * inv_sz[0], max_c[0])))));
        int gz0 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((min_z + off[2]) * inv_sz[2]))));
        int gz1 = (std::max)(0, (std::min)(47, static_cast<int>(floorf((std::min)((max_z + off[2]) * inv_sz[2], max_c[2])))));

        uint32_t seen_ids[128] = {};
        uint32_t out_n = 0;
        for (int gz = gz0; gz <= gz1 && out_n < cap; ++gz) {
            for (int gx = gx0; gx <= gx1 && out_n < cap; ++gx) {
                uint32_t bucket = static_cast<uint32_t>(gz * 48 + gx);
                const uintptr_t baddr = base + TRENCHER_OFF_GRID_BASE + static_cast<size_t>(bucket) * 0x40;
                const uint8_t* slots = *reinterpret_cast<const uint8_t* const*>(baddr + 0x00);
                uint32_t count = *reinterpret_cast<const uint32_t*>(baddr + 0x0C);
                if (!slots || count == 0 || count > 4096) continue;

                for (uint32_t i = 0; i < count && out_n < cap; ++i) {
                    const uint8_t* s = slots + static_cast<size_t>(i) * 0x70;
                    uint32_t sflags = *reinterpret_cast<const uint32_t*>(s + 0x68);
                    uint32_t obj_id = *reinterpret_cast<const uint32_t*>(s + 0x54);
                    if (obj_id == 0xFFFFFFFFu || (sflags & 5u) != 1u) continue;

                    const float* sp = reinterpret_cast<const float*>(s + 0x00);
                    if (!std::isfinite(sp[0]) || !std::isfinite(sp[1]) || !std::isfinite(sp[2])) continue;

                    bool dup = false;
                    for (uint32_t k = 0; k < out_n; ++k) {
                        if (seen_ids[k] == obj_id) { dup = true; break; }
                    }
                    if (dup) continue;

                    if (out_n < 128) seen_ids[out_n] = obj_id;
                    LosObstacle obs{};
                    obs.x        = sp[0];
                    obs.y        = sp[1];
                    obs.z        = sp[2];
                    obs.radius_m = 4.5f;
                    obs.height_m = 5.5f;
                    out_buf[out_n++] = obs;
                }
            }
        }
        return out_n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static bool seh_save_gamecam_bookmark(void* intereff, CameraBookmark* out_bm) {
    __try {
        if (!intereff || !out_bm) return false;
        void* gc = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_GAMECAM);
        if (!gc) return false;
        const auto* base = reinterpret_cast<const uint8_t*>(gc);
        const float* gp  = reinterpret_cast<const float*>(base + GAMECAM_OFF_GROUND);
        float h     = *reinterpret_cast<const float*>(base + GAMECAM_OFF_HEIGHT);
        float yaw   = *reinterpret_cast<const float*>(base + GAMECAM_OFF_YAW);
        float pitch = *reinterpret_cast<const float*>(base + GAMECAM_OFF_PITCH);

        if (!std::isfinite(gp[0]) || !std::isfinite(gp[1]) || !std::isfinite(gp[2]) ||
            !std::isfinite(h) || !std::isfinite(yaw) || !std::isfinite(pitch)) {
            return false;
        }
        if (h < 0.5f || h > 5000.0f) return false;

        out_bm->saved  = true;
        out_bm->x      = gp[0];
        out_bm->y      = gp[1];
        out_bm->z      = gp[2];
        out_bm->height = h;
        out_bm->yaw    = yaw;
        out_bm->pitch  = pitch;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool seh_restore_gamecam_bookmark(void* intereff, const CameraBookmark* bm, float ground_y) {
    __try {
        if (!intereff || !bm || !bm->saved) return false;
        void* gc = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_GAMECAM);
        if (!gc) return false;

        // Cleanly detach any unit-follow target first via i_gamecam->vt[0x58](gc, nullptr)
        auto vt = *reinterpret_cast<void***>(gc);
        using SetFollow_t = void(__fastcall*)(void*, void*);
        reinterpret_cast<SetFollow_t>(vt[0x58 / 8])(gc, nullptr);

        auto* base = reinterpret_cast<uint8_t*>(gc);
        memset(base + GAMECAM_OFF_VEL1, 0, 48); // zero inertia vec4s
        memset(base + GAMECAM_OFF_VEL2, 0, 32);
        *(base + GAMECAM_OFF_MODE433) = 0;
        *(base + GAMECAM_OFF_FLAG450) = 0;
        *(base + GAMECAM_OFF_FLAG4A8) = 0;

        float* gp = reinterpret_cast<float*>(base + GAMECAM_OFF_GROUND);
        gp[0] = bm->x;
        gp[1] = std::isfinite(ground_y) ? ground_y : bm->y;
        gp[2] = bm->z;
        gp[3] = 0.0f;
        *reinterpret_cast<float*>(base + GAMECAM_OFF_HEIGHT) = bm->height;
        *reinterpret_cast<float*>(base + GAMECAM_OFF_YAW)    = bm->yaw;
        *reinterpret_cast<float*>(base + GAMECAM_OFF_PITCH)  = bm->pitch;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static bool seh_get_player_side(void* intereff, uint32_t* out_side) {
    __try {
        if (!intereff || !out_side) return false;
        auto base = reinterpret_cast<uintptr_t>(intereff);
        void* gs = *reinterpret_cast<void**>(base + INTERF_OFF_GAMESPEC);
        if (!gs) {
            void* tr = *reinterpret_cast<void**>(base + INTERF_OFF_TRENCHER);
            if (tr) gs = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(tr) + TRENCHER_OFF_GAMESPEC);
        }
        if (!gs) return false;
        auto vt = *reinterpret_cast<void***>(gs);
        using GetInfo_t = uint8_t*(__fastcall*)(void*);
        uint8_t* info = reinterpret_cast<GetInfo_t>(vt[0x28 / 8])(gs);
        if (!info) return false;
        *out_side = *reinterpret_cast<uint32_t*>(info + 0x90);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static uint32_t seh_collect_unit_snapshots(void* intereff, uint32_t player_side,
                                             UnitTrackSnapshot* out_buf, uint32_t cap) {
    __try {
        if (!intereff || !out_buf || cap == 0) return 0;
        void* divs = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_DIVISIONS);
        if (!divs) return 0;
        auto dvt = *reinterpret_cast<void***>(divs);

        using GetHandles_t = void*(__fastcall*)(void*);
        using GetDivUnit_t = uint8_t*(__fastcall*)(void*, uint32_t);
        using GetMembers_t = void*(__fastcall*)(void*, uint32_t, uint32_t, uint32_t);
        using GetLink_t    = int32_t(__fastcall*)(void*, uint32_t);
        using GetPos_t     = const float*(__fastcall*)(void*);
        using IsFlag_t     = uint8_t(__fastcall*)(void*);

        void* harr = reinterpret_cast<GetHandles_t>(dvt[0x88 / 8])(divs);
        if (!harr) return 0;
        const uint32_t* hptr = *reinterpret_cast<const uint32_t* const*>(harr);
        uint32_t hcnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(harr) + 0x0C);
        if (!hptr || hcnt == 0 || hcnt > 2048) return 0;

        auto get_du      = reinterpret_cast<GetDivUnit_t>(dvt[0x58 / 8]);
        auto get_members = reinterpret_cast<GetMembers_t>(dvt[0x60 / 8]);
        auto get_link    = reinterpret_cast<GetLink_t>(dvt[0x218 / 8]);

        uint32_t out_n = 0;
        for (uint32_t i = 0; i < hcnt && out_n < cap; ++i) {
            uint32_t h = hptr[i] & ~0x1Fu;
            if (!h) continue;
            uint8_t* du = get_du(divs, h);
            if (!du) continue;

            uint32_t side     = *reinterpret_cast<const uint32_t*>(du + DIVUNIT_OFF_SIDE);
            uint32_t flags3a8 = *reinterpret_cast<const uint32_t*>(du + DIVUNIT_OFF_FLAGS);
            uint32_t parent_h = *reinterpret_cast<const uint32_t*>(du + DIVUNIT_OFF_PARENT_H) & ~0x1Fu;

            UnitTrackSnapshot snap{};
            snap.handle      = h;
            snap.is_friendly = (side == player_side);
            snap.active      = (flags3a8 & 1u) != 0;
            snap.parent_h    = parent_h;
            snap.cfg_tr_type = *reinterpret_cast<const uint32_t*>(du + DIVUNIT_OFF_TR_TYPE);
            snap.link_state  = snap.is_friendly ? get_link(divs, h) : -1;

            void* veh = *reinterpret_cast<void**>(du + DIVUNIT_OFF_VEH);
            if (!veh) veh = *reinterpret_cast<void**>(du + DIVUNIT_OFF_VEH_ALT);
            if (veh) {
                snap.is_vehicle = true;
                auto vvt = *reinterpret_cast<void***>(veh);
                snap.veh_alive   = reinterpret_cast<IsFlag_t>(vvt[0xD0 / 8])(veh) != 0;
                snap.veh_immob   = reinterpret_cast<IsFlag_t>(vvt[0x238 / 8])(veh) != 0;
                // NOTE: vt[0x368] compares [veh+0x3A44] >= 60.0f (verified adv_physic!0x180131A10)
                // and is NOT gun-disabled. Leave false until the true weapon-damage slot is verified.
                snap.veh_gun_out = false;
                if (snap.is_friendly) {
                    snap.is_spotted = true;
                } else {
                    float vis_t = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(veh) + TECHN_OFF_VIS_TIMER);
                    snap.is_spotted = std::isfinite(vis_t) && vis_t > 0.05f;
                }
                const float* p = reinterpret_cast<GetPos_t>(vvt[0x58 / 8])(veh);
                if (p && std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2])) {
                    snap.x = p[0]; snap.y = p[1]; snap.z = p[2];
                }
            } else {
                snap.is_vehicle = false;
                snap.is_spotted = snap.is_friendly;
                void* marr = get_members(divs, h, 1, 0);
                if (marr) {
                    void* const* ptrs = *reinterpret_cast<void* const* const*>(marr);
                    uint32_t cnt = *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(marr) + 0x0C);
                    if (ptrs && cnt > 0 && cnt <= 256) {
                        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                        uint32_t live = 0;
                        for (uint32_t k = 0; k < cnt; ++k) {
                            void* s = ptrs[k];
                            if (!s) continue;
                            auto svt = *reinterpret_cast<void***>(s);
                            if (!reinterpret_cast<IsFlag_t>(svt[0xD0 / 8])(s)) continue;
                            const float* p = reinterpret_cast<GetPos_t>(svt[0x58 / 8])(s);
                            if (!p || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
                            sx += p[0]; sy += p[1]; sz += p[2];
                            ++live;
                        }
                        snap.live_men = live;
                        if (live > 0) {
                            float inv = 1.0f / static_cast<float>(live);
                            snap.x = sx * inv; snap.y = sy * inv; snap.z = sz * inv;
                        }
                    }
                }
            }

            out_buf[out_n++] = snap;
        }
        return out_n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static uint32_t seh_read_binoc_mode(void* intereff) {
    __try {
        if (!intereff) return 0;
        return *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_BINOC);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static bool seh_apply_commander_clamp(void* intereff, float tx, float tz, float th,
                                      bool clamp_pos, bool clamp_alt, float ground_y) {
    __try {
        if (!intereff) return false;
        void* gc = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(intereff) + INTERF_OFF_GAMECAM);
        if (!gc) return false;
        auto* base = reinterpret_cast<uint8_t*>(gc);
        if (clamp_pos) {
            float* gp = reinterpret_cast<float*>(base + GAMECAM_OFF_GROUND);
            gp[0] = tx;
            gp[1] = std::isfinite(ground_y) ? ground_y : gp[1];
            gp[2] = tz;
            memset(base + GAMECAM_OFF_VEL1, 0, 32);
        }
        if (clamp_alt) {
            *reinterpret_cast<float*>(base + GAMECAM_OFF_HEIGHT) = th;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool read_cursor_scaled(void* game_hwnd, float sw, float sh, float* out_sx, float* out_sy,
                        float* out_ndc_x, float* out_ndc_y) {
    HWND hwnd = reinterpret_cast<HWND>(game_hwnd);
    if (!hwnd || !IsWindow(hwnd)) return false;
    POINT pt{};
    if (!GetCursorPos(&pt)) return false;
    if (!ScreenToClient(hwnd, &pt)) return false;
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return false;
    float cw = static_cast<float>(rc.right - rc.left);
    float ch = static_cast<float>(rc.bottom - rc.top);
    if (cw < 16.0f || ch < 16.0f) return false;
    if (pt.x < 0 || pt.y < 0 || pt.x >= rc.right || pt.y >= rc.bottom) return false;
    if (out_sx)    *out_sx    = static_cast<float>(pt.x) * (sw / cw);
    if (out_sy)    *out_sy    = static_cast<float>(pt.y) * (sh / ch);
    if (out_ndc_x) *out_ndc_x = (static_cast<float>(pt.x) / cw) * 2.0f - 1.0f;
    if (out_ndc_y) *out_ndc_y = 1.0f - (static_cast<float>(pt.y) / ch) * 2.0f;
    return true;
}

void save_bookmark_slot(void* intereff, int slot_idx, bool map_open) {
    if (slot_idx < 0 || slot_idx >= 4) return;
    if (map_open) {
        set_toast("CLOSE 2D MAP FOR CAMERA BOOKMARKS", true);
        return;
    }
    CameraBookmark bm{};
    if (seh_save_gamecam_bookmark(intereff, &bm)) {
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            g_bookmarks[slot_idx] = bm;
        }
        char msg[64];
        snprintf(msg, sizeof(msg), "SAVED CAM BOOKMARK %d", slot_idx + 1);
        set_toast(msg, false);
        LOG_INFO("Saved camera bookmark %d at (%.1f, %.1f, %.1f) h=%.1f",
                 slot_idx + 1, bm.x, bm.y, bm.z, bm.height);
    }
}

void jump_bookmark_slot(void* intereff, int slot_idx, bool map_open) {
    if (slot_idx < 0 || slot_idx >= 4) return;
    if (map_open) {
        set_toast("CLOSE 2D MAP FOR CAMERA BOOKMARKS", true);
        return;
    }
    CameraBookmark bm{};
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        bm = g_bookmarks[slot_idx];
    }
    if (!bm.saved) {
        char msg[64];
        snprintf(msg, sizeof(msg), "BOOKMARK %d NOT SET (CLICK SET)", slot_idx + 1);
        set_toast(msg, true);
        return;
    }
    float gy = bm.y;
    seh_get_ground_height(intereff, bm.x, bm.z, &gy);
    if (seh_restore_gamecam_bookmark(intereff, &bm, gy)) {
        char msg[64];
        snprintf(msg, sizeof(msg), "CAMERA -> BOOKMARK %d", slot_idx + 1);
        set_toast(msg, false);
    }
}

void jump_to_world_pos(void* intereff, float wx, float wy, float wz, bool map_open, const char* toast_label) {
    if (map_open) {
        set_toast("CLOSE 2D MAP TO JUMP TO ALERT", true);
        return;
    }
    CameraBookmark cur{};
    if (!seh_save_gamecam_bookmark(intereff, &cur)) {
        cur.yaw    = 0.0f;
        cur.pitch  = 0.65f;
        cur.height = 45.0f;
    }
    cur.saved = true;
    cur.x = wx;
    cur.y = wy;
    cur.z = wz;
    if (cur.height < 28.0f) cur.height = 42.0f;
    if (cur.height > 140.0f) cur.height = 85.0f;
    float gy = wy;
    seh_get_ground_height(intereff, wx, wz, &gy);
    if (seh_restore_gamecam_bookmark(intereff, &cur, gy) && toast_label) {
        set_toast(toast_label, false);
    }
}

} // namespace

void load_config(const char* ini_path_utf8) {
    QolConfig cfg;
    if (ini_path_utf8 && ini_path_utf8[0]) {
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            g_ini_path = ini_path_utf8;
        }
        cfg.master_enabled     = GetPrivateProfileIntA("general", "enabled", 1, ini_path_utf8) != 0;
        cfg.show_toolbar       = GetPrivateProfileIntA("general", "show_toolbar", 1, ini_path_utf8) != 0;
        cfg.toolbar_collapsed  = GetPrivateProfileIntA("general", "toolbar_collapsed", 0, ini_path_utf8) != 0;
        int tx                 = static_cast<int>(GetPrivateProfileIntA("general", "toolbar_x", -1, ini_path_utf8));
        int ty                 = static_cast<int>(GetPrivateProfileIntA("general", "toolbar_y", -1, ini_path_utf8));
        cfg.toolbar_x_permil   = (tx >= 0 && tx <= 1000) ? tx : -1;
        cfg.toolbar_y_permil   = (ty >= 0 && ty <= 1000) ? ty : -1;
        cfg.show_legend        = GetPrivateProfileIntA("general", "show_legend", 1, ini_path_utf8) != 0;
        cfg.cover_on_start     = GetPrivateProfileIntA("cover", "enabled_on_start", 0, ini_path_utf8) != 0;
        cfg.show_natural_cover = GetPrivateProfileIntA("cover", "show_natural_cover", 1, ini_path_utf8) != 0;
        cfg.cover_radius_m     = (std::max)(30.0f, (std::min)(300.0f, read_ini_float("cover", "radius_m", 120.0f, ini_path_utf8)));
        int max_m              = GetPrivateProfileIntA("cover", "max_markers", 80, ini_path_utf8);
        cfg.cover_max_markers  = static_cast<uint32_t>((std::max)(16, (std::min)(240, max_m)));
        cfg.cover_max_cam_h_m  = (std::max)(100.0f, (std::min)(2000.0f, read_ini_float("cover", "max_cam_height_m", 450.0f, ini_path_utf8)));

        cfg.range_on_start     = GetPrivateProfileIntA("rangefinder", "enabled_on_start", 0, ini_path_utf8) != 0;
        cfg.rings_on_start     = GetPrivateProfileIntA("rangefinder", "show_range_rings", 1, ini_path_utf8) != 0;
        cfg.show_elev_profile  = GetPrivateProfileIntA("rangefinder", "show_elev_profile", 1, ini_path_utf8) != 0;
        char ring_buf[128]{};
        GetPrivateProfileStringA("rangefinder", "ring_distances_m", "250,500,1000,1500", ring_buf, sizeof(ring_buf), ini_path_utf8);
        cfg.ring_distances_m   = parse_ring_distances(ring_buf);
        cfg.vehicle_hull_m     = (std::max)(0.4f, (std::min)(3.5f, read_ini_float("rangefinder", "vehicle_hull_m", 1.2f, ini_path_utf8)));
        cfg.vehicle_turret_m   = (std::max)(cfg.vehicle_hull_m + 0.2f, (std::min)(5.0f, read_ini_float("rangefinder", "vehicle_turret_m", 2.3f, ini_path_utf8)));
        cfg.target_height_m    = (std::max)(0.5f, (std::min)(4.0f, read_ini_float("rangefinder", "target_height_m", 1.8f, ini_path_utf8)));
        cfg.infantry_low_m     = (std::max)(0.3f, (std::min)(2.0f, read_ini_float("rangefinder", "infantry_low_m", 1.0f, ini_path_utf8)));
        cfg.infantry_eye_m     = (std::max)(cfg.infantry_low_m + 0.1f, (std::min)(2.5f, read_ini_float("rangefinder", "infantry_eye_m", 1.6f, ini_path_utf8)));

        cfg.bookmarks_enabled  = GetPrivateProfileIntA("bookmarks", "enabled", 1, ini_path_utf8) != 0;
        cfg.show_world_markers = GetPrivateProfileIntA("bookmarks", "show_world_markers", 1, ini_path_utf8) != 0;

        cfg.cmd_view_on_start   = GetPrivateProfileIntA("commander_view", "enabled_on_start", 0, ini_path_utf8) != 0;
        cfg.cmd_tether_radius_m = (std::max)(10.0f, (std::min)(500.0f, read_ini_float("commander_view", "tether_radius_m", 45.0f, ini_path_utf8)));
        cfg.cmd_max_altitude_m  = (std::max)(3.0f,  (std::min)(100.0f, read_ini_float("commander_view", "max_altitude_m", 12.0f, ini_path_utf8)));
        cfg.cmd_strict_radius_m = (std::max)(5.0f,  (std::min)(200.0f, read_ini_float("commander_view", "strict_radius_m", 18.0f, ini_path_utf8)));
        cfg.cmd_strict_alt_m    = (std::max)(2.0f,  (std::min)(50.0f,  read_ini_float("commander_view", "strict_altitude_m", 6.0f, ini_path_utf8)));

        cfg.feed_on_start       = GetPrivateProfileIntA("feed", "enabled_on_start", 1, ini_path_utf8) != 0;
        cfg.feed_duration_sec   = (std::max)(4.0f, (std::min)(60.0f, read_ini_float("feed", "event_duration_sec", 14.0f, ini_path_utf8)));

        cfg.comms_on_start      = GetPrivateProfileIntA("comms", "enabled_on_start", 0, ini_path_utf8) != 0;

        cfg.optics_on_start     = GetPrivateProfileIntA("optics", "enabled_on_start", 1, ini_path_utf8) != 0;
        int ost                 = static_cast<int>(GetPrivateProfileIntA("optics", "style", -1, ini_path_utf8));
        cfg.optics_style        = (ost >= -1 && ost <= 3) ? ost : -1;
        cfg.optics_night_glow   = GetPrivateProfileIntA("optics", "night_glow", 0, ini_path_utf8) != 0;
    }

    bool cmd_strict_init = false;
    if (ini_path_utf8 && ini_path_utf8[0]) {
        cmd_strict_init = GetPrivateProfileIntA("commander_view", "strict_on_start", 0, ini_path_utf8) != 0;
    }

    {
        std::lock_guard<std::mutex> lk(g_mtx);
        g_cfg = cfg;
    }
    g_master_enabled.store(cfg.master_enabled);
    g_show_toolbar.store(cfg.show_toolbar);
    g_toolbar_collapsed.store(cfg.toolbar_collapsed);
    g_toolbar_x_permil.store(cfg.toolbar_x_permil);
    g_toolbar_y_permil.store(cfg.toolbar_y_permil);
    g_cover_on.store(cfg.cover_on_start);
    g_natural_on.store(cfg.show_natural_cover);
    g_range_on.store(cfg.range_on_start);
    g_rings_on.store(cfg.rings_on_start);
    g_cam_pins_on.store(cfg.show_world_markers);
    g_cmd_view_on.store(cfg.cmd_view_on_start);
    g_cmd_strict.store(cmd_strict_init);
    g_feed_on.store(cfg.feed_on_start);
    g_comms_on.store(cfg.comms_on_start);
    g_optics_on.store(cfg.optics_on_start);
    g_optics_style.store(cfg.optics_style);
    g_optics_night_glow.store(cfg.optics_night_glow);
}

void reset_battle_state() {
    std::lock_guard<std::mutex> lk(g_mtx);
    for (auto& b : g_bookmarks) b = CameraBookmark{};
    g_rings_cached_valid = false;
    g_rings_cached.clear();
    g_mouse_queue.clear();
    g_drag_pending = false;
    g_drag_active  = false;
    g_feed_tracker.reset();
    g_cached_comm_links.clear();
    g_cached_hq_pos.clear();
    g_cached_friendly_xz.clear();
    g_last_unit_poll_ms = 0;
    g_player_side = 0;
    g_logged_player_side = false;
    g_has_prev_jump_cam = false;
    g_last_alert_jump_ms = 0;
    g_alert_cycle_idx = 0;
    g_hq_hop_idx = 0;
    g_toast_text.clear();
    g_toast_ms = 0;
    g_snap = QolRenderSnapshot{};
}

void on_frame_update(void* intereff, void* game_hwnd, bool menu_open, bool window_focused) {
    g_last_hwnd.store(reinterpret_cast<HWND>(game_hwnd));
    g_last_menu_open.store(menu_open);
    g_last_focused.store(window_focused);

    if (!window_focused || menu_open ||
        (((::GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) &&
         ((::GetAsyncKeyState(VK_RBUTTON) & 0x8000) == 0))) {
        g_ui_mouse_held.store(false);
    }

    QolConfig cfg;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        cfg = g_cfg;
    }
    if (!cfg.master_enabled || !intereff) {
        std::lock_guard<std::mutex> lk(g_mtx);
        g_snap.master_enabled = false;
        return;
    }

    float vp[16] = {}, eye[3] = {};
    bool map_open = false;
    bool has_cam = seh_read_camera_and_map(intereff, vp, eye, &map_open);

    const float sw = g_screen_w.load();
    const float sh = g_screen_h.load();
    float mouse_x = -1.0f, mouse_y = -1.0f;
    float ndc_x = 0.0f, ndc_y = 0.0f;
    bool has_cursor = false;
    if (window_focused && !menu_open) {
        has_cursor = read_cursor_scaled(game_hwnd, sw, sh, &mouse_x, &mouse_y, &ndc_x, &ndc_y);
    }

    // Poll division snapshots at ~5 Hz for Battle Feed, Command Links, and Commander View tether
    const uint64_t now_ms = GetTickCount64();
    std::vector<FeedEvent> active_feed;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        if (now_ms - g_last_unit_poll_ms >= 200) {
            g_last_unit_poll_ms = now_ms;
            uint32_t player_side = 0;
            if (seh_get_player_side(intereff, &player_side)) {
                g_player_side = player_side;
                if (!g_logged_player_side) {
                    g_logged_player_side = true;
                    LOG_INFO("Player side FourCC: 0x%08X", player_side);
                }
                std::vector<UnitTrackSnapshot> units(512);
                uint32_t un = seh_collect_unit_snapshots(intereff, player_side, units.data(), 512);
                units.resize(un);

                g_feed_tracker.update(units, now_ms);

                std::vector<uint32_t> hq_handles;
                build_comm_links(units, g_cached_comm_links, hq_handles);
                g_cached_hq_pos.clear();
                for (uint32_t hq_h : hq_handles) {
                    for (const auto& u : units) {
                        if (u.handle == hq_h) {
                            g_cached_hq_pos.push_back({u.x, u.y, u.z});
                            break;
                        }
                    }
                }

                g_cached_friendly_xz.clear();
                for (const auto& u : units) {
                    if (u.is_friendly && u.active && (u.is_vehicle ? u.veh_alive : u.live_men > 0)) {
                        g_cached_friendly_xz.push_back({u.x, u.z});
                    }
                }
            }
        }
        if (g_feed_on.load()) {
            active_feed = g_feed_tracker.active_events(now_ms, cfg.feed_duration_sec, 4);
        }
    }

    // Helper lambdas for Alert jump / Back Cam / HQ Hop
    auto save_prev_cam_if_needed = [&]() {
        CameraBookmark cur{};
        if (seh_save_gamecam_bookmark(intereff, &cur)) {
            std::lock_guard<std::mutex> lk(g_mtx);
            g_prev_jump_cam = cur;
            g_has_prev_jump_cam = true;
        }
    };

    auto jump_to_prev_cam = [&]() {
        if (map_open) {
            set_toast("CLOSE 2D MAP FOR CAMERA RETURN", true);
            return;
        }
        CameraBookmark prev_bm{};
        bool has_prev = false;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            has_prev = g_has_prev_jump_cam;
            prev_bm  = g_prev_jump_cam;
        }
        if (!has_prev || !prev_bm.saved) {
            set_toast("NO PREVIOUS CAMERA POSITION", true);
            return;
        }
        float gy = prev_bm.y;
        seh_get_ground_height(intereff, prev_bm.x, prev_bm.z, &gy);
        if (seh_restore_gamecam_bookmark(intereff, &prev_bm, gy)) {
            set_toast("CAMERA -> PREVIOUS VIEW", false);
        }
    };

    auto hop_to_next_hq = [&]() {
        if (map_open) {
            set_toast("CLOSE 2D MAP FOR HQ HOP", true);
            return;
        }
        std::vector<WorldPt> targets;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            if (!g_cached_hq_pos.empty()) {
                targets = g_cached_hq_pos;
            } else {
                for (const auto& p : g_cached_friendly_xz) {
                    targets.push_back({p.x, 0.0f, p.z});
                }
            }
        }
        if (targets.empty()) {
            set_toast("NO FRIENDLY UNITS AVAILABLE", true);
            return;
        }
        size_t idx = g_hq_hop_idx % targets.size();
        g_hq_hop_idx = (idx + 1) % targets.size();
        const auto& pt = targets[idx];
        float gy = pt.y;
        seh_get_ground_height(intereff, pt.x, pt.z, &gy);

        CameraBookmark cur{};
        if (!seh_save_gamecam_bookmark(intereff, &cur)) {
            cur.yaw = 0.0f; cur.pitch = 0.65f; cur.height = 32.0f;
        }
        cur.saved = true;
        cur.x = pt.x; cur.y = gy; cur.z = pt.z;
        float cmd_alt_lim = g_cmd_strict.load() ? cfg.cmd_strict_alt_m : cfg.cmd_max_altitude_m;
        cur.height = g_cmd_view_on.load() ? (std::min)(cmd_alt_lim * 0.75f, 10.0f) : 32.0f;
        if (seh_restore_gamecam_bookmark(intereff, &cur, gy)) {
            char msg[48];
            snprintf(msg, sizeof(msg), "CUPOLA -> UNIT %zu/%zu", idx + 1, targets.size());
            set_toast(msg, false);
        }
    };

    auto dispatch_ui_button = [&](UiButtonId btn, bool right_click) {
        switch (btn) {
            case UiButtonId::Collapse: toggle_toolbar_collapsed(); break;
            case UiButtonId::Cover:
                if (right_click) toggle_natural_cover();
                else             toggle_cover();
                break;
            case UiButtonId::Los:        toggle_rangefinder(); break;
            case UiButtonId::Rings:
                if (right_click) {
                    int next_p = (g_ring_preset.load() + 1) % 3;
                    g_ring_preset.store(next_p);
                    g_rings_on.store(true);
                    g_rings_cached_valid = false;
                    const char* plbl = (next_p == 1) ? "RANGE RINGS: INFANTRY / AT (100-600M)"
                                     : (next_p == 2) ? "RANGE RINGS: HEAVY ARMOR (500-2000M)"
                                                     : "RANGE RINGS: DEFAULT / INI";
                    set_toast(plbl, false);
                } else {
                    toggle_rings();
                }
                break;
            case UiButtonId::Comms:      toggle_comms(); break;
            case UiButtonId::Drawer:     toggle_panel(); break;
            case UiButtonId::NatCover:   toggle_natural_cover(); break;
            case UiButtonId::CamPins:    toggle_cam_pins(); break;
            case UiButtonId::Optics:
                if (right_click) cycle_optics_style();
                else             toggle_optics();
                break;
            case UiButtonId::OpticsNight: toggle_optics_night_glow(); break;
            case UiButtonId::CmdView:
                if (right_click) toggle_cmd_strict();
                else             toggle_cmd_view();
                break;
            case UiButtonId::BattleFeed: toggle_feed(); break;
            case UiButtonId::PrevCam:    jump_to_prev_cam(); break;
            case UiButtonId::CmdHop:     hop_to_next_hq(); break;
            case UiButtonId::CamJump1: case UiButtonId::CamJump2:
            case UiButtonId::CamJump3: case UiButtonId::CamJump4: {
                int idx = static_cast<int>(btn) - static_cast<int>(UiButtonId::CamJump1);
                if (right_click) save_bookmark_slot(intereff, idx, map_open);
                else                jump_bookmark_slot(intereff, idx, map_open);
                break;
            }
            case UiButtonId::CamSet1: case UiButtonId::CamSet2:
            case UiButtonId::CamSet3: case UiButtonId::CamSet4: {
                int idx = static_cast<int>(btn) - static_cast<int>(UiButtonId::CamSet1);
                save_bookmark_slot(intereff, idx, map_open);
                break;
            }
            case UiButtonId::FeedRow0: case UiButtonId::FeedRow1:
            case UiButtonId::FeedRow2: case UiButtonId::FeedRow3: {
                size_t fidx = static_cast<size_t>(static_cast<int>(btn) - static_cast<int>(UiButtonId::FeedRow0));
                if (fidx < active_feed.size()) {
                    save_prev_cam_if_needed();
                    jump_to_world_pos(intereff, active_feed[fidx].x, active_feed[fidx].y,
                                      active_feed[fidx].z, map_open, "CAMERA -> ALERT");
                }
                break;
            }
            case UiButtonId::None:
            default: break;
        }
    };

    // Process queued UI mouse events & toolbar dragging on the main engine thread
    if (cfg.show_toolbar && !menu_open) {
        std::deque<UiMouseEvent> events;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            events.swap(g_mouse_queue);
        }
        auto lay = compute_toolbar_layout(sw, sh, g_toolbar_collapsed.load(), g_panel_open.load(),
                                          static_cast<int>(active_feed.size()),
                                          g_toolbar_x_permil.load(), g_toolbar_y_permil.load());

        for (const auto& ev : events) {
            if (ev.is_down) {
                if (ev.right_click) {
                    UiButtonId btn = hit_test_button(lay, ev.x, ev.y);
                    dispatch_ui_button(btn, true);
                } else if (lay.toolbar_bounds.contains(ev.x, ev.y)) {
                    g_drag_pending = true;
                    g_drag_active  = false;
                    g_drag_start_x = ev.x;
                    g_drag_start_y = ev.y;
                    g_drag_grab_x  = ev.x - lay.toolbar_bounds.x;
                    g_drag_grab_y  = ev.y - lay.toolbar_bounds.y;
                } else {
                    UiButtonId btn = hit_test_button(lay, ev.x, ev.y);
                    dispatch_ui_button(btn, false);
                }
            } else {
                if (!ev.right_click && g_drag_pending) {
                    bool was_dragging = g_drag_active;
                    g_drag_pending = false;
                    g_drag_active  = false;
                    if (was_dragging) {
                        save_preferences();
                        set_toast("TOOLBAR POSITION SAVED", false);
                    } else {
                        UiButtonId btn = hit_test_button(lay, ev.x, ev.y);
                        dispatch_ui_button(btn, false);
                    }
                }
            }
        }

        if (g_drag_pending && has_cursor && g_ui_mouse_held.load()) {
            float dx = mouse_x - g_drag_start_x;
            float dy = mouse_y - g_drag_start_y;
            float thresh = 5.0f * lay.ui_scale;
            if (!g_drag_active && (dx * dx + dy * dy) > (thresh * thresh)) {
                g_drag_active = true;
            }
            if (g_drag_active) {
                constexpr float kSafeMinX = 184.0f;
                const float     kSafeMaxX = sw - 60.0f;
                constexpr float kSafeMinY = 54.0f;
                const float     kSafeMaxY = sh - 130.0f;
                float span_x = (std::max)(1.0f, (kSafeMaxX - lay.toolbar_bounds.w) - kSafeMinX);
                float span_y = (std::max)(1.0f, (kSafeMaxY - lay.toolbar_bounds.h) - kSafeMinY);
                float nx = (mouse_x - g_drag_grab_x - kSafeMinX) / span_x;
                float ny = (mouse_y - g_drag_grab_y - kSafeMinY) / span_y;
                int px = static_cast<int>((std::max)(0.0f, (std::min)(1.0f, nx)) * 1000.0f + 0.5f);
                int py = static_cast<int>((std::max)(0.0f, (std::min)(1.0f, ny)) * 1000.0f + 0.5f);
                g_toolbar_x_permil.store(px);
                g_toolbar_y_permil.store(py);
            }
        } else if (!g_ui_mouse_held.load() && g_drag_pending) {
            if (g_drag_active) save_preferences();
            g_drag_pending = false;
            g_drag_active  = false;
        }
    }

    // Edge-triggered hotkeys (focus-guarded, never active when menu is open)
    if (window_focused && !menu_open) {
        bool alt  = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;

        bool k_c = alt && !ctrl && ((GetAsyncKeyState('C') & 0x8000) != 0);
        bool k_r = alt && !ctrl && ((GetAsyncKeyState('R') & 0x8000) != 0);
        bool k_g = alt && !ctrl && ((GetAsyncKeyState('G') & 0x8000) != 0);
        bool k_q = alt && !ctrl && ((GetAsyncKeyState('Q') & 0x8000) != 0);
        bool k_l = alt && !ctrl && ((GetAsyncKeyState('L') & 0x8000) != 0);
        bool k_f = alt && !ctrl && ((GetAsyncKeyState('F') & 0x8000) != 0);
        bool k_m = alt && !ctrl && ((GetAsyncKeyState('M') & 0x8000) != 0);
        bool k_o = alt && !ctrl && ((GetAsyncKeyState('O') & 0x8000) != 0);
        bool k_j = alt && !ctrl && ((GetAsyncKeyState('J') & 0x8000) != 0);
        bool k_n = alt && !ctrl && ((GetAsyncKeyState('N') & 0x8000) != 0);
        bool k_b = alt && !ctrl && ((GetAsyncKeyState('B') & 0x8000) != 0);
        bool k_h = alt && !ctrl && ((GetAsyncKeyState('H') & 0x8000) != 0);

        if (k_c && !g_prev_c) toggle_cover();
        if (k_r && !g_prev_r) toggle_rangefinder();
        if (k_g && !g_prev_g) toggle_rings();
        if (k_l && !g_prev_l) toggle_comms();
        if (k_f && !g_prev_f) toggle_feed();
        if (k_m && !g_prev_m) toggle_cmd_view();
        if (k_o && !g_prev_o) toggle_optics();
        if (k_n && !g_prev_n) toggle_optics_night_glow();
        if (k_b && !g_prev_b) jump_to_prev_cam();
        if (k_h && !g_prev_h) hop_to_next_hq();
        if (k_q && !g_prev_q) {
            if (g_toolbar_collapsed.load()) g_toolbar_collapsed.store(false);
            toggle_panel();
        }
        if (k_j && !g_prev_j) {
            FeedEvent lat{};
            bool has_lat = false;
            size_t total_hist = 0;
            size_t chosen_idx = 0;
            bool is_cycling = (now_ms - g_last_alert_jump_ms) <= 2500;
            if (!is_cycling) {
                save_prev_cam_if_needed();
                g_alert_cycle_idx = 0;
            }
            {
                std::lock_guard<std::mutex> lk(g_mtx);
                total_hist = g_feed_tracker.event_history_count();
                if (total_hist > 0) {
                    chosen_idx = g_alert_cycle_idx % total_hist;
                    has_lat = g_feed_tracker.get_history_event(chosen_idx, &lat);
                    g_alert_cycle_idx = (chosen_idx + 1) % total_hist;
                }
            }
            g_last_alert_jump_ms = now_ms;
            if (has_lat) {
                char msg[64];
                snprintf(msg, sizeof(msg), "ALERT %zu/%zu: %s", chosen_idx + 1, total_hist, lat.text.c_str());
                jump_to_world_pos(intereff, lat.x, lat.y, lat.z, map_open, msg);
            } else {
                set_toast("NO BATTLE ALERTS YET", true);
            }
        }

        g_prev_c = k_c; g_prev_r = k_r; g_prev_g = k_g; g_prev_q = k_q;
        g_prev_l = k_l; g_prev_f = k_f; g_prev_m = k_m; g_prev_o = k_o; g_prev_j = k_j;
        g_prev_n = k_n; g_prev_b = k_b; g_prev_h = k_h;

        if (cfg.bookmarks_enabled) {
            for (int i = 0; i < 4; ++i) {
                bool k_num = alt && ((GetAsyncKeyState('1' + i) & 0x8000) != 0);
                if (k_num && !g_prev_num[i]) {
                    if (ctrl) save_bookmark_slot(intereff, i, map_open);
                    else      jump_bookmark_slot(intereff, i, map_open);
                }
                g_prev_num[i] = k_num;
            }
        }
    } else {
        g_prev_c = g_prev_r = g_prev_g = g_prev_q = false;
        g_prev_l = g_prev_f = g_prev_m = g_prev_o = g_prev_j = false;
        g_prev_n = g_prev_b = g_prev_h = false;
        for (bool& b : g_prev_num) b = false;
    }

    // Apply Diegetic Commander View tether (3D camera only, disabled when 2D map open)
    bool cmd_on     = g_cmd_view_on.load();
    bool cmd_strict = g_cmd_strict.load();
    float cmd_rad   = cmd_strict ? cfg.cmd_strict_radius_m : cfg.cmd_tether_radius_m;
    float cmd_alt   = cmd_strict ? cfg.cmd_strict_alt_m    : cfg.cmd_max_altitude_m;
    CommanderClampResult cmd_res{};
    if (cmd_on && has_cam && !map_open) {
        CameraBookmark cur_cam{};
        if (seh_save_gamecam_bookmark(intereff, &cur_cam)) {
            std::vector<Vec2XZ> pts;
            {
                std::lock_guard<std::mutex> lk(g_mtx);
                pts = g_cached_friendly_xz;
            }
            cmd_res = clamp_commander_camera(cur_cam.x, cur_cam.z, cur_cam.height, pts, cmd_rad, cmd_alt);
            if (cmd_res.active && (cmd_res.tether_clamped || cmd_res.alt_clamped)) {
                float gy = cur_cam.y;
                if (cmd_res.tether_clamped) seh_get_ground_height(intereff, cmd_res.out_x, cmd_res.out_z, &gy);
                seh_apply_commander_clamp(intereff, cmd_res.out_x, cmd_res.out_z, cmd_res.out_h,
                                          cmd_res.tether_clamped, cmd_res.alt_clamped, gy);
            }
        }
    }

    // Build snapshot data
    QolRenderSnapshot next{};
    next.master_enabled     = true;
    next.has_cam            = has_cam;
    next.map_open           = map_open;
    next.cover_on           = g_cover_on.load();
    next.show_natural_cover = g_natural_on.load();
    next.cover_radius_m     = cfg.cover_radius_m;
    next.range_on           = g_range_on.load();
    next.rings_on           = g_rings_on.load();
    next.bookmarks_enabled  = cfg.bookmarks_enabled;
    next.show_world_markers = g_cam_pins_on.load();
    next.show_toolbar       = cfg.show_toolbar;
    next.toolbar_collapsed  = g_toolbar_collapsed.load();
    next.toolbar_x_permil   = g_toolbar_x_permil.load();
    next.toolbar_y_permil   = g_toolbar_y_permil.load();
    next.show_legend        = cfg.show_legend;
    next.panel_open         = g_panel_open.load();
    next.menu_open          = menu_open;
    next.mouse_x            = mouse_x;
    next.mouse_y            = mouse_y;
    next.mouse_down         = g_ui_mouse_held.load();

    next.cmd_view_on        = cmd_on;
    next.cmd_strict         = cmd_strict;
    next.cmd_tether_active  = cmd_res.active;
    next.cmd_tether_clamped = cmd_res.tether_clamped || cmd_res.alt_clamped;
    next.cmd_radius_m       = cmd_rad;
    next.cmd_proximity      = cmd_res.proximity_ratio;
    if (cmd_res.active) {
        next.cmd_anchor[0] = cmd_res.anchor_x;
        next.cmd_anchor[1] = eye[1];
        next.cmd_anchor[2] = cmd_res.anchor_z;
        if (cmd_res.proximity_ratio >= 0.78f) {
            constexpr int kCmdSegs = 32;
            constexpr float kTwoPi = 6.283185307f;
            next.cmd_tether_ring.reserve(kCmdSegs + 1);
            for (int s = 0; s <= kCmdSegs; ++s) {
                float ang = (static_cast<float>(s % kCmdSegs) / static_cast<float>(kCmdSegs)) * kTwoPi;
                float rx = cmd_res.anchor_x + cosf(ang) * cmd_rad;
                float rz = cmd_res.anchor_z + sinf(ang) * cmd_rad;
                float ry = eye[1];
                seh_get_ground_height(intereff, rx, rz, &ry);
                next.cmd_tether_ring.push_back({rx, ry + 0.35f, rz});
            }
        }
    }

    next.feed_on            = g_feed_on.load();
    next.feed_dur_sec       = cfg.feed_duration_sec;
    next.feed_events        = active_feed;

    next.comms_on              = g_comms_on.load();
    next.optics_on             = g_optics_on.load();
    next.optics_style          = g_optics_style.load();
    next.player_side           = g_player_side;
    next.resolved_optics_style = resolve_optics_style(next.optics_style, g_player_side);
    next.optics_night_glow     = g_optics_night_glow.load();
    next.binoc_mode            = (has_cam && !map_open) ? seh_read_binoc_mode(intereff) : 0;

    if (has_cam && next.optics_on && next.binoc_mode != 0) {
        next.optics_mil_px = compute_mil_px_from_vp(vp, sh);
        float inv_vp[16] = {};
        if (invert_mat4(vp, inv_vp)) {
            auto unp0 = [&](float nz, float p[3]) -> bool {
                float x = nz * inv_vp[8] + inv_vp[12];
                float z = nz * inv_vp[10] + inv_vp[14];
                float w = nz * inv_vp[11] + inv_vp[15];
                if (fabsf(w) < 1e-8f) return false;
                p[0] = x / w; p[1] = 0.0f; p[2] = z / w;
                return std::isfinite(p[0]) && std::isfinite(p[2]);
            };
            float pa[3], pb[3];
            if (unp0(0.05f, pa) && unp0(0.95f, pb)) {
                float cwa = pa[0]*vp[3] + pa[2]*vp[11] + vp[15];
                float cwb = pb[0]*vp[3] + pb[2]*vp[11] + vp[15];
                float fx = (cwb < cwa) ? (pa[0] - pb[0]) : (pb[0] - pa[0]);
                float fz = (cwb < cwa) ? (pa[2] - pb[2]) : (pb[2] - pa[2]);
                next.cam_azimuth_deg = compute_azimuth_deg(fx, fz);
            }
            float center_hit[3] = {};
            if (raycast_ndc_to_terrain(intereff, vp, inv_vp, eye, 0.0f, 0.0f, center_hit)) {
                float dx = center_hit[0] - eye[0];
                float dy = center_hit[1] - eye[1];
                float dz = center_hit[2] - eye[2];
                next.has_optics_range = true;
                next.optics_range_m   = sqrtf(dx * dx + dy * dy + dz * dz);
            }
        }
    }

    float cam_h = 0.0f;
    if (has_cam) {
        float gy = eye[1];
        if (seh_get_ground_height(intereff, eye[0], eye[2], &gy)) {
            cam_h = (std::max)(0.0f, eye[1] - gy);
        }
        next.cam_height_m = cam_h;
    }

    // Skip terrain raycasting when cursor is hovering our own UI toolbar/drawer/feed
    bool over_ui = false;
    if (has_cursor && next.show_toolbar && !menu_open) {
        auto lay = compute_toolbar_layout(sw, sh, next.toolbar_collapsed, next.panel_open,
                                          static_cast<int>(active_feed.size()),
                                          next.toolbar_x_permil, next.toolbar_y_permil);
        over_ui = point_in_ui(lay, mouse_x, mouse_y);
    }

    // Cursor terrain hit (needed if Cover Inspector or Rangefinder is ON)
    float cursor_hit[3] = {};
    bool  has_cursor_hit = false;
    if (has_cam && !map_open && has_cursor && !over_ui && (next.cover_on || next.range_on)) {
        float inv_vp[16] = {};
        if (invert_mat4(vp, inv_vp)) {
            has_cursor_hit = raycast_ndc_to_terrain(intereff, vp, inv_vp, eye, ndc_x, ndc_y, cursor_hit);
        }
    }

    // 1. Cover Inspector sampling
    if (has_cam && !map_open && next.cover_on && cam_h <= cfg.cover_max_cam_h_m) {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        bool has_anchor = false;
        if (has_cursor_hit) {
            ax = cursor_hit[0]; ay = cursor_hit[1]; az = cursor_hit[2];
            has_anchor = true;
        } else {
            float upos[3] = {};
            bool is_veh = false;
            if (seh_query_primary_selected_unit(intereff, upos, &is_veh)) {
                ax = upos[0]; ay = upos[1]; az = upos[2];
                has_anchor = true;
            }
        }
        if (has_anchor) {
            next.has_cover_anchor = true;
            next.cover_anchor[0] = ax; next.cover_anchor[1] = ay; next.cover_anchor[2] = az;
            std::vector<CoverSlot> raw(512);
            uint32_t n = seh_collect_raw_cover_slots(intereff, ax, az, cfg.cover_radius_m,
                                                     next.show_natural_cover, raw.data(), 512);
            raw.resize(n);
            dedup_and_sort_cover_slots(raw, ax, az, cfg.cover_radius_m, cfg.cover_max_markers);
            next.cover_slots = std::move(raw);
            if (has_cursor_hit) {
                float best_d2 = 4.5f * 4.5f;
                for (const auto& cs : next.cover_slots) {
                    float dx = cs.x - cursor_hit[0];
                    float dz = cs.z - cursor_hit[2];
                    float d2 = dx * dx + dz * dz;
                    if (d2 <= best_d2) {
                        best_d2 = d2;
                        next.has_hovered_cover = true;
                        next.hovered_cover     = cs;
                    }
                }
            }
        }
    }

    // 2. Rangefinder, LOS & Range Rings
    if (has_cam && !map_open && next.range_on) {
        float upos[3] = {};
        float udir[3] = {0.0f, 0.0f, 1.0f};
        bool is_veh = false;
        bool has_dir = false;
        if (seh_query_primary_selected_unit(intereff, upos, &is_veh, udir, &has_dir)) {
            next.has_unit = true;
            next.is_vehicle = is_veh;
            next.has_unit_dir = has_dir;
            memcpy(next.unit_pos, upos, sizeof(upos));
            memcpy(next.unit_dir, udir, sizeof(udir));

            if (is_veh && has_dir) {
                constexpr float kWedgeRad = 28.0f;
                constexpr float kHalfCone = 30.0f * (kPi / 180.0f);
                float base_ang = atan2f(udir[0], udir[2]);
                next.front_wedge_pts.reserve(10);
                for (int w = 0; w <= 8; ++w) {
                    float a = base_ang - kHalfCone + (2.0f * kHalfCone) * (static_cast<float>(w) / 8.0f);
                    float wx = upos[0] + sinf(a) * kWedgeRad;
                    float wz = upos[2] + cosf(a) * kWedgeRad;
                    float wy = upos[1];
                    seh_get_ground_height(intereff, wx, wz, &wy);
                    next.front_wedge_pts.push_back({wx, wy + 0.35f, wz});
                }
            }

            if (has_cursor_hit) {
                next.has_los = true;
                next.show_elev_profile = cfg.show_elev_profile;
                memcpy(next.target_pos, cursor_hit, sizeof(cursor_hit));

                float sample_y[kLosSampleCount] = {};
                next.los_path.reserve(kLosSampleCount + 2);
                next.los_ground_ys.reserve(kLosSampleCount + 2);
                next.los_path.push_back({upos[0], upos[1] + 0.35f, upos[2]});
                next.los_ground_ys.push_back(upos[1]);
                for (int i = 0; i < kLosSampleCount; ++i) {
                    float t = static_cast<float>(i + 1) / static_cast<float>(kLosSampleCount + 1);
                    float sx = upos[0] + (cursor_hit[0] - upos[0]) * t;
                    float sz = upos[2] + (cursor_hit[2] - upos[2]) * t;
                    float sy = upos[1] + (cursor_hit[1] - upos[1]) * t;
                    seh_get_ground_height(intereff, sx, sz, &sy);
                    sample_y[i] = sy;
                    next.los_path.push_back({sx, sy + 0.35f, sz});
                    next.los_ground_ys.push_back(sy);
                }
                next.los_path.push_back({cursor_hit[0], cursor_hit[1] + 0.35f, cursor_hit[2]});
                next.los_ground_ys.push_back(cursor_hit[1]);

                std::vector<LosObstacle> obstacles(128);
                uint32_t obs_n = seh_collect_building_obstacles(
                    intereff, upos[0], upos[2], cursor_hit[0], cursor_hit[2], obstacles.data(), 128);
                obstacles.resize(obs_n);

                float low_h  = is_veh ? cfg.vehicle_hull_m   : cfg.infantry_low_m;
                float high_h = is_veh ? cfg.vehicle_turret_m : cfg.infantry_eye_m;
                next.los_eye_h_m    = high_h;
                next.los_target_h_m = cfg.target_height_m;
                next.los = evaluate_terrain_los(upos, cursor_hit, is_veh, low_h, high_h,
                                                cfg.target_height_m, sample_y, kLosSampleCount,
                                                obstacles.data(), obstacles.size());
            }

            if (next.rings_on) {
                int preset = g_ring_preset.load();
                float dx = upos[0] - g_rings_cached_pos[0];
                float dz = upos[2] - g_rings_cached_pos[2];
                if (!g_rings_cached_valid || g_rings_cached_preset != preset || (dx * dx + dz * dz) > 2.25f) {
                    std::vector<float> active_radii;
                    if (preset == 1)      active_radii = {100.0f, 250.0f, 400.0f, 600.0f};
                    else if (preset == 2) active_radii = {500.0f, 1000.0f, 1500.0f, 2000.0f};
                    else                  active_radii = cfg.ring_distances_m;

                    g_rings_cached.clear();
                    g_rings_cached.reserve(active_radii.size());
                    constexpr float kTwoPi = 6.283185307f;
                    for (float r : active_radii) {
                        RangeRing ring;
                        ring.radius_m = r;
                        ring.pts.reserve(kRingSegments + 1);
                        for (int s = 0; s <= kRingSegments; ++s) {
                            float ang = (static_cast<float>(s % kRingSegments) / static_cast<float>(kRingSegments)) * kTwoPi;
                            float rx = upos[0] + cosf(ang) * r;
                            float rz = upos[2] + sinf(ang) * r;
                            float ry = upos[1];
                            seh_get_ground_height(intereff, rx, rz, &ry);
                            ring.pts.push_back({rx, ry + 0.35f, rz});
                        }
                        g_rings_cached.push_back(std::move(ring));
                    }
                    memcpy(g_rings_cached_pos, upos, sizeof(upos));
                    g_rings_cached_preset = preset;
                    g_rings_cached_valid = true;
                }
                next.rings = g_rings_cached;
            }
        }
    }

    // 3. Copy bookmarks, comms, & toast into snapshot
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        for (int i = 0; i < 4; ++i) next.bookmarks[i] = g_bookmarks[i];
        if (next.comms_on) {
            next.comm_links   = g_cached_comm_links;
            next.hq_positions = g_cached_hq_pos;
        }
        if (!g_toast_text.empty()) {
            float age = static_cast<float>(GetTickCount64() - g_toast_ms) * 0.001f;
            if (age < 2.8f) {
                next.has_toast     = true;
                next.toast_text    = g_toast_text;
                next.toast_is_warn = g_toast_warn;
                next.toast_age_sec = age;
            } else {
                g_toast_text.clear();
            }
        }
        g_snap = std::move(next);
    }
}

QolRenderSnapshot get_render_snapshot() {
    std::lock_guard<std::mutex> lk(g_mtx);
    return g_snap;
}

void set_screen_dims(float sw, float sh) {
    if (sw > 16.0f && sh > 16.0f) {
        g_screen_w.store(sw);
        g_screen_h.store(sh);
    }
}

bool is_pointer_over_ui() {
    if (!g_master_enabled.load() || !g_show_toolbar.load() ||
        g_last_menu_open.load() || !g_last_focused.load()) {
        return false;
    }
    HWND hwnd = g_last_hwnd.load();
    float sw = g_screen_w.load();
    float sh = g_screen_h.load();
    float mx = -1.0f, my = -1.0f;
    if (!read_cursor_scaled(hwnd, sw, sh, &mx, &my, nullptr, nullptr)) return false;
    int feed_n = 0;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        feed_n = static_cast<int>(g_snap.feed_events.size());
    }
    auto lay = compute_toolbar_layout(sw, sh, g_toolbar_collapsed.load(), g_panel_open.load(), feed_n,
                                      g_toolbar_x_permil.load(), g_toolbar_y_permil.load());
    return point_in_ui(lay, mx, my);
}

static void push_mouse_event(float client_x, float client_y, bool is_right_click, bool is_down) {
    HWND hwnd = g_last_hwnd.load();
    float sw = g_screen_w.load();
    float sh = g_screen_h.load();
    float sx = client_x, sy = client_y;
    if (hwnd && IsWindow(hwnd)) {
        RECT rc{};
        if (GetClientRect(hwnd, &rc)) {
            float cw = static_cast<float>(rc.right - rc.left);
            float ch = static_cast<float>(rc.bottom - rc.top);
            if (cw >= 16.0f && ch >= 16.0f) {
                sx = client_x * (sw / cw);
                sy = client_y * (sh / ch);
            }
        }
    }
    std::lock_guard<std::mutex> lk(g_mtx);
    if (g_mouse_queue.size() < 32) {
        g_mouse_queue.push_back({sx, sy, is_right_click, is_down});
    }
}

void on_ui_mouse_down(float client_x, float client_y, bool is_right_click) {
    push_mouse_event(client_x, client_y, is_right_click, true);
}

void on_ui_mouse_up(float client_x, float client_y, bool is_right_click) {
    push_mouse_event(client_x, client_y, is_right_click, false);
}

void on_ui_mouse_click(float client_x, float client_y, bool is_right_click) {
    push_mouse_event(client_x, client_y, is_right_click, true);
    if (!is_right_click) push_mouse_event(client_x, client_y, false, false);
}

void set_ui_mouse_held(bool held) { g_ui_mouse_held.store(held); }
bool is_ui_mouse_held()           { return g_ui_mouse_held.load(); }

bool is_cover_on()          { return g_cover_on.load(); }
bool is_natural_cover_on()  { return g_natural_on.load(); }
bool is_rangefinder_on()    { return g_range_on.load(); }
bool is_rings_on()          { return g_rings_on.load(); }
bool is_panel_open()        { return g_panel_open.load(); }
bool is_cam_pins_on()       { return g_cam_pins_on.load(); }
bool is_toolbar_collapsed() { return g_toolbar_collapsed.load(); }
bool is_comms_on()          { return g_comms_on.load(); }
bool is_optics_on()         { return g_optics_on.load(); }
bool is_optics_night_glow() { return g_optics_night_glow.load(); }
bool is_cmd_view_on()       { return g_cmd_view_on.load(); }
bool is_cmd_strict()        { return g_cmd_strict.load(); }
bool is_feed_on()           { return g_feed_on.load(); }

void toggle_cover() {
    bool v = !g_cover_on.load();
    g_cover_on.store(v);
    set_toast(v ? "COVER INSPECTOR ON" : "COVER INSPECTOR OFF", false);
}

void toggle_natural_cover() {
    bool v = !g_natural_on.load();
    g_natural_on.store(v);
    save_preferences();
    set_toast(v ? "NATURAL COVER SHOWN" : "NATURAL COVER HIDDEN", false);
}

void toggle_rangefinder() {
    bool v = !g_range_on.load();
    g_range_on.store(v);
    set_toast(v ? "RANGEFINDER / LOS ON" : "RANGEFINDER / LOS OFF", false);
}

void toggle_rings() {
    bool v = !g_rings_on.load();
    g_rings_on.store(v);
    save_preferences();
    set_toast(v ? "RANGE RINGS ON" : "RANGE RINGS OFF", false);
}

void toggle_panel() {
    bool v = !g_panel_open.load();
    g_panel_open.store(v);
}

void toggle_cam_pins() {
    bool v = !g_cam_pins_on.load();
    g_cam_pins_on.store(v);
    save_preferences();
    set_toast(v ? "CAM BOOKMARK PINS ON" : "CAM BOOKMARK PINS OFF", false);
}

void toggle_toolbar_collapsed() {
    bool v = !g_toolbar_collapsed.load();
    g_toolbar_collapsed.store(v);
    if (v) g_panel_open.store(false);
    save_preferences();
}

void toggle_comms() {
    bool v = !g_comms_on.load();
    g_comms_on.store(v);
    set_toast(v ? "COMMAND LINKS ON" : "COMMAND LINKS OFF", false);
}

void toggle_optics() {
    bool v = !g_optics_on.load();
    g_optics_on.store(v);
    save_preferences();
    set_toast(v ? "OPTICAL RETICLE ON" : "OPTICAL RETICLE OFF", false);
}

int get_optics_style() {
    return g_optics_style.load();
}

void cycle_optics_style() {
    static const char* kNames[5] = {
        "OPTICS: AUTO (FACTION)",
        "OPTICS: DIENSTGLAS 6x30",
        "OPTICS: SOVIET B6x30",
        "OPTICS: TZF 9b / 12",
        "OPTICS: TMFD-7 / PT-4-7",
    };
    int cur = g_optics_style.load();
    int next = (cur < -1 || cur >= 3) ? -1 : (cur + 1);
    g_optics_style.store(next);
    if (!g_optics_on.load()) g_optics_on.store(true);
    save_preferences();
    set_toast(kNames[next + 1], false);
}

void toggle_optics_night_glow() {
    bool v = !g_optics_night_glow.load();
    g_optics_night_glow.store(v);
    save_preferences();
    set_toast(v ? "OPTICS: NIGHT ILLUM ON" : "OPTICS: NIGHT ILLUM OFF", false);
}

void toggle_cmd_view() {
    bool v = !g_cmd_view_on.load();
    g_cmd_view_on.store(v);
    set_toast(v ? (g_cmd_strict.load() ? "COMMANDER VIEW ON (STRICT)" : "COMMANDER VIEW ON") : "COMMANDER VIEW OFF", false);
}

void toggle_cmd_strict() {
    bool v = !g_cmd_strict.load();
    g_cmd_strict.store(v);
    if (!g_cmd_view_on.load()) g_cmd_view_on.store(true);
    save_preferences();
    set_toast(v ? "COMMANDER VIEW: STRICT TETHER" : "COMMANDER VIEW: STANDARD TETHER", false);
}

void toggle_feed() {
    bool v = !g_feed_on.load();
    g_feed_on.store(v);
    save_preferences();
    set_toast(v ? "BATTLE EVENT FEED ON" : "BATTLE EVENT FEED OFF", false);
}

} // namespace gtmf::qol
