#include "../src/common/game_build.h"
#include "../src/common/unit_state.h"
#include "../src/qol/qol_math.h"
#include "../src/qol/qol_features.h"
#include "../src/qol/qol_ui_layout.h"
#include "../src/common/hook.h"
#include "../src/common/log.h"
#include "../../gtmf_mod_manager/sdk/gtmf_plugin_api.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace gtmf::qol;

namespace {

int g_tests_run = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", #cond, __LINE__); \
        return 1; \
    } \
} while (0)

int test_mat4_and_projection() {
    ++g_tests_run;
    // Simple scale/translate matrix
    float m[16] = {
        2.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 3.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        4.0f, -6.0f, 2.0f, 1.0f
    };
    float inv[16] = {};
    CHECK(invert_mat4(m, inv));

    // Verify m * inv == I
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += m[r * 4 + k] * inv[k * 4 + c];
            float exp = (r == c) ? 1.0f : 0.0f;
            CHECK(fabsf(s - exp) < 1e-4f);
        }
    }

    // Identity VP projects (0, 0, 0) to screen center (640, 360)
    float id[16] = {
        1,0,0,0,
        0,1,0,0,
        0,0,1,0,
        0,0,0,1
    };
    float sx = 0.0f, sy = 0.0f;
    CHECK(project_world_vp(id, 1280.0f, 720.0f, 0.0f, 0.0f, 0.0f, &sx, &sy));
    CHECK(fabsf(sx - 640.0f) < 1e-3f);
    CHECK(fabsf(sy - 360.0f) < 1e-3f);

    // Behind-camera point (cw <= 0.1) returns false
    float behind[16] = {
        1,0,0,0,
        0,1,0,0,
        0,0,1,1,
        0,0,0,-5.0f
    };
    CHECK(!project_world_vp(behind, 1280.0f, 720.0f, 0.0f, 0.0f, 0.0f, &sx, &sy));
    printf("  [PASS] test_mat4_and_projection\n");
    return 0;
}

int test_terrain_los_and_hulldown() {
    ++g_tests_run;
    float unit_pos[3]   = {0.0f, 10.0f, 0.0f};
    float target_pos[3] = {100.0f, 10.0f, 0.0f};
    float samples[10]   = {};

    // 1. Flat ground -> TerrainClear
    for (float& y : samples) y = 10.0f;
    auto ev_clear = evaluate_terrain_los(unit_pos, target_pos, true, 1.2f, 2.3f, 1.8f, samples, 10);
    CHECK(ev_clear.status == LosStatus::TerrainClear);
    CHECK(fabsf(ev_clear.range_m - 100.0f) < 0.1f);
    CHECK(fabsf(ev_clear.elev_delta_m) < 0.01f);
    CHECK(!ev_clear.has_crest);

    // 2. Ridge at sample 4 (t = 5/11 = 0.4545) height 11.7m:
    //    low ray (10+1.2=11.2 -> 11.8, at t=0.4545 -> 11.47) is BLOCKED (11.7 > 11.47 + 0.15),
    //    high ray (10+2.3=12.3 -> 11.8, at t=0.4545 -> 12.07) CLEARS (11.7 <= 12.07 + 0.15) -> HullDown!
    samples[4] = 11.75f;
    auto ev_hd = evaluate_terrain_los(unit_pos, target_pos, true, 1.2f, 2.3f, 1.8f, samples, 10);
    CHECK(ev_hd.status == LosStatus::HullDown);
    CHECK(ev_hd.has_crest);
    CHECK(fabsf(ev_hd.crest_x - 100.0f * (5.0f / 11.0f)) < 0.1f);

    // 3. Tall ridge at sample 4 height 14.0m -> RidgeBlocked
    samples[4] = 14.0f;
    auto ev_blk = evaluate_terrain_los(unit_pos, target_pos, true, 1.2f, 2.3f, 1.8f, samples, 10);
    CHECK(ev_blk.status == LosStatus::RidgeBlocked);
    CHECK(ev_blk.has_crest);
    CHECK(ev_blk.block_frac < 0.5f);

    // 4. Uphill slope calculation
    float high_target[3] = {100.0f, 20.0f, 0.0f};
    for (float& y : samples) y = 10.0f;
    auto ev_slope = evaluate_terrain_los(unit_pos, high_target, false, 1.0f, 1.6f, 1.8f, samples, 10);
    CHECK(fabsf(ev_slope.elev_delta_m - 10.0f) < 0.01f);
    CHECK(ev_slope.slope_deg > 5.5f && ev_slope.slope_deg < 6.0f);

    printf("  [PASS] test_terrain_los_and_hulldown\n");
    return 0;
}

int test_cover_classification_and_dedup() {
    ++g_tests_run;
    CoverTier tier = CoverTier::Natural;

    // Inactive / disabled rejected
    CHECK(!classify_cover_slot(0x00u, 0xFFFFFFFFu, 3.0f, 0.0f, &tier));
    CHECK(!classify_cover_slot(0x05u, 0xFFFFFFFFu, 3.0f, 0.0f, &tier));

    // All 5 tiers
    CHECK(classify_cover_slot(0x01u, 0xFFFFFFFFu, 1.1f, 0.0f, &tier) && tier == CoverTier::Natural);
    CHECK(classify_cover_slot(0x03u, 0xFFFFFFFFu, 1.5f, 1.0f, &tier) && tier == CoverTier::Crater);
    CHECK(classify_cover_slot(0x03u, 42u,         2.0f, 0.0f, &tier) && tier == CoverTier::Building);
    CHECK(classify_cover_slot(0x03u, 0xFFFFFFFFu, 3.0f, 0.0f, &tier) && tier == CoverTier::DugTrench);
    CHECK(classify_cover_slot(0x03u, 0xFFFFFFFFu, 5.0f, 0.0f, &tier) && tier == CoverTier::Fortification);

    // Spatial dedup within 2.5m keeps highest tier
    std::vector<CoverSlot> slots;
    auto mk_slot = [](float x, float y, float z, float prio, CoverTier t) {
        CoverSlot s{};
        s.x = x; s.y = y; s.z = z; s.prio = prio; s.fade = 1.0f; s.tier = t;
        return s;
    };
    slots.push_back(mk_slot(10.0f, 0.0f, 10.0f, 1.1f, CoverTier::Natural));
    slots.push_back(mk_slot(11.0f, 0.0f, 10.5f, 3.0f, CoverTier::DugTrench));
    slots.push_back(mk_slot(50.0f, 0.0f, 50.0f, 5.0f, CoverTier::Fortification));
    slots.push_back(mk_slot(300.0f, 0.0f, 300.0f, 5.0f, CoverTier::Fortification)); // out of radius

    dedup_and_sort_cover_slots(slots, 0.0f, 0.0f, 120.0f, 80);
    CHECK(slots.size() == 2);
    CHECK(slots[0].tier == CoverTier::DugTrench);
    CHECK(slots[1].tier == CoverTier::Fortification);

    printf("  [PASS] test_cover_classification_and_dedup\n");
    return 0;
}

using TestTargetFn = int(__fastcall*)(int);
gtmf::hook::InlineHook g_hk_a;
gtmf::hook::InlineHook g_hk_b;
std::vector<char> g_call_order;

int __fastcall Detour_A(int v) {
    g_call_order.push_back('A');
    auto orig = reinterpret_cast<TestTargetFn>(g_hk_a.trampoline);
    return orig(v + 1);
}

int __fastcall Detour_B(int v) {
    g_call_order.push_back('B');
    auto orig = reinterpret_cast<TestTargetFn>(g_hk_b.trampoline);
    return orig(v * 2);
}

int test_hook_chaining() {
    ++g_tests_run;
    // Build a clean 32-byte RWX function:
    //   mov eax, ecx ; add eax, 10 ; ret ; nop...
    // Bytes: 89 C8 (2) | 83 C0 0A (3) | C3 (1) | 90 * 26
    // Wait: stolen_len = 14 must land on instruction boundary, so put 14+ bytes BEFORE ret!
    //   89 C8       mov eax, ecx
    //   90 * 12     12 NOPs (14 bytes total!)
    //   83 C0 0A    add eax, 10
    //   C3          ret
    uint8_t* fn_buf = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(fn_buf != nullptr);
    memset(fn_buf, 0x90, 64);
    fn_buf[0]  = 0x89; fn_buf[1]  = 0xC8; // mov eax, ecx
    fn_buf[14] = 0x83; fn_buf[15] = 0xC0; fn_buf[16] = 0x0A; // add eax, 10
    fn_buf[17] = 0xC3; // ret
    FlushInstructionCache(GetCurrentProcess(), fn_buf, 64);

    auto target = reinterpret_cast<TestTargetFn>(fn_buf);
    CHECK(target(5) == 15);

    uint8_t expected[2] = {0x89, 0xC8};
    CHECK(gtmf::hook::install_inline_or_chain(g_hk_a, fn_buf, reinterpret_cast<void*>(&Detour_A), 14, expected, 2));
    CHECK(!g_hk_a.chained);

    CHECK(gtmf::hook::install_inline_or_chain(g_hk_b, fn_buf, reinterpret_cast<void*>(&Detour_B), 14, expected, 2));
    CHECK(g_hk_b.chained);

    g_call_order.clear();
    // B(5) -> A(10) -> orig(11) -> 21
    int res = target(5);
    CHECK(res == 21);
    CHECK(g_call_order.size() == 2 && g_call_order[0] == 'B' && g_call_order[1] == 'A');

    // Unhook B then A -> back to original
    gtmf::hook::remove_inline(g_hk_b);
    g_call_order.clear();
    CHECK(target(5) == 16);
    CHECK(g_call_order.size() == 1 && g_call_order[0] == 'A');

    gtmf::hook::remove_inline(g_hk_a);
    CHECK(target(5) == 15);

    VirtualFree(fn_buf, 0, MEM_RELEASE);
    printf("  [PASS] test_hook_chaining\n");
    return 0;
}

int test_ui_layout_and_hit_testing() {
    ++g_tests_run;
    const float resolutions[4][2] = {{1280.0f, 720.0f}, {1920.0f, 1080.0f}, {2560.0f, 1440.0f}, {3840.0f, 2160.0f}};
    for (const auto& res : resolutions) {
        float sw = res[0], sh = res[1];

        // Collapsed state: inside GTMF safe margins (x >= 184, x+w <= sw-60, y >= 54, y+h <= sh-130)
        auto col = compute_toolbar_layout(sw, sh, true, true);
        CHECK(col.collapsed);
        CHECK(!col.drawer_open);
        CHECK(col.toolbar_bounds.x >= 184.0f);
        CHECK(col.toolbar_bounds.x + col.toolbar_bounds.w <= sw - 60.0f);
        CHECK(col.toolbar_bounds.y >= 54.0f);
        CHECK(col.toolbar_bounds.y + col.toolbar_bounds.h <= sh - 130.0f);
        CHECK(hit_test_button(col, col.btn_collapse.x + 5.0f, col.btn_collapse.y + 5.0f) == UiButtonId::Collapse);
        CHECK(hit_test_button(col, 10.0f, 10.0f) == UiButtonId::None);

        // Expanded + Drawer open + 4 Feed rows: inside GTMF safe margins, zero overlap
        auto exp = compute_toolbar_layout(sw, sh, false, true, 4);
        CHECK(!exp.collapsed);
        CHECK(exp.drawer_open);
        CHECK(exp.feed_row_count == 4);
        CHECK(exp.toolbar_bounds.x >= 184.0f);
        CHECK(exp.toolbar_bounds.x + exp.toolbar_bounds.w <= sw - 60.0f);
        CHECK(exp.drawer_bounds.y + exp.drawer_bounds.h <= sh - 130.0f);
        CHECK(exp.feed_bounds.x >= 184.0f);
        CHECK(exp.feed_bounds.x + exp.feed_bounds.w < exp.toolbar_bounds.x);
        CHECK(exp.feed_bounds.y + exp.feed_bounds.h <= sh - 130.0f);
        CHECK(point_in_ui(exp, exp.btn_cover.x + 4.0f, exp.btn_cover.y + 4.0f));
        CHECK(point_in_ui(exp, exp.btn_cam_set[3].x + 4.0f, exp.btn_cam_set[3].y + 4.0f));
        CHECK(point_in_ui(exp, exp.btn_feed[2].x + 10.0f, exp.btn_feed[2].y + 10.0f));
        CHECK(!point_in_ui(exp, 100.0f, 100.0f));

        auto center_of = [](const UiRect& r, float* ox, float* oy) {
            *ox = r.x + r.w * 0.5f;
            *oy = r.y + r.h * 0.5f;
        };
        struct { UiRect r; UiButtonId id; } cases[] = {
            {exp.btn_collapse,     UiButtonId::Collapse},
            {exp.btn_cover,        UiButtonId::Cover},
            {exp.btn_los,          UiButtonId::Los},
            {exp.btn_rings,        UiButtonId::Rings},
            {exp.btn_comms,        UiButtonId::Comms},
            {exp.btn_drawer,       UiButtonId::Drawer},
            {exp.btn_nat_cover,    UiButtonId::NatCover},
            {exp.btn_cam_pins,     UiButtonId::CamPins},
            {exp.btn_optics,       UiButtonId::Optics},
            {exp.btn_optics_night, UiButtonId::OpticsNight},
            {exp.btn_cmd_view,     UiButtonId::CmdView},
            {exp.btn_battle_feed,  UiButtonId::BattleFeed},
            {exp.btn_prev_cam,     UiButtonId::PrevCam},
            {exp.btn_cmd_hop,      UiButtonId::CmdHop},
            {exp.btn_cam_jump[0],  UiButtonId::CamJump1},
            {exp.btn_cam_jump[1],  UiButtonId::CamJump2},
            {exp.btn_cam_jump[2],  UiButtonId::CamJump3},
            {exp.btn_cam_jump[3],  UiButtonId::CamJump4},
            {exp.btn_cam_set[0],   UiButtonId::CamSet1},
            {exp.btn_cam_set[1],   UiButtonId::CamSet2},
            {exp.btn_cam_set[2],   UiButtonId::CamSet3},
            {exp.btn_cam_set[3],   UiButtonId::CamSet4},
            {exp.btn_feed[0],      UiButtonId::FeedRow0},
            {exp.btn_feed[1],      UiButtonId::FeedRow1},
            {exp.btn_feed[2],      UiButtonId::FeedRow2},
            {exp.btn_feed[3],      UiButtonId::FeedRow3},
        };
        for (const auto& c : cases) {
            float cx = 0.0f, cy = 0.0f;
            center_of(c.r, &cx, &cy);
            CHECK(hit_test_button(exp, cx, cy) == c.id);
        }

        // Dragged near bottom-right: drawer must flip cleanly ABOVE the toolbar inside safe bounds
        auto bot = compute_toolbar_layout(sw, sh, false, true, 0, 1000, 1000);
        CHECK(bot.drawer_bounds.y + bot.drawer_bounds.h <= bot.toolbar_bounds.y);
        CHECK(bot.drawer_bounds.y >= 54.0f);
    }
    printf("  [PASS] test_ui_layout_and_hit_testing\n");
    return 0;
}

int test_commander_view_clamping() {
    ++g_tests_run;
    std::vector<Vec2XZ> empty;
    auto r0 = clamp_commander_camera(100.0f, 200.0f, 80.0f, empty, 45.0f, 12.0f);
    CHECK(!r0.active && !r0.tether_clamped && !r0.alt_clamped);

    std::vector<Vec2XZ> pts = {{0.0f, 0.0f}, {100.0f, 0.0f}};
    auto r_in = clamp_commander_camera(10.0f, 10.0f, 8.0f, pts, 45.0f, 12.0f);
    CHECK(r_in.active && !r_in.tether_clamped && !r_in.alt_clamped);

    auto r_out = clamp_commander_camera(160.0f, 0.0f, 25.0f, pts, 45.0f, 12.0f);
    CHECK(r_out.active && r_out.tether_clamped && r_out.alt_clamped);
    CHECK(fabsf(r_out.out_x - 145.0f) < 0.01f);
    CHECK(fabsf(r_out.out_z - 0.0f) < 0.01f);
    CHECK(fabsf(r_out.out_h - 12.0f) < 0.01f);

    printf("  [PASS] test_commander_view_clamping\n");
    return 0;
}

int test_battle_feed_tracker() {
    ++g_tests_run;
    BattleFeedTracker tr;
    std::vector<UnitTrackSnapshot> units;
    UnitTrackSnapshot tank{0x100, true, true, true, 0, true, false, false, 10.0f, 5.0f, 20.0f, 0, 0, true};
    UnitTrackSnapshot sq{0x200, true, false, true, 8, false, false, false, 30.0f, 5.0f, 40.0f, 0x300, 1, true};
    // Unspotted enemy armor present from battle start MUST NOT be swallowed during warmup
    UnitTrackSnapshot hidden_enemy{0x880, false, true, true, 0, true, false, false, 150.0f, 5.0f, 150.0f, 0, -1, false};
    units.push_back(tank);
    units.push_back(sq);
    units.push_back(hidden_enemy);

    // Warm-up baseline (t=1000..2500): zero alerts emitted
    tr.update(units, 1000);
    tr.update(units, 2500);
    CHECK(tr.active_events(2500).empty());

    // Post-warmup (t=3500): tank immobilized, squad loses 3 men, unspotted reinforcement arrives
    units[0].veh_immob = true;
    units[1].live_men = 5;
    units.push_back({0x900, false, true, true, 0, true, false, false, 200.0f, 5.0f, 200.0f, 0, -1, false});
    tr.update(units, 3500);
    auto ev1 = tr.active_events(3500);
    // Only immobilized + heavy losses (NO contact leak for unspotted enemies!)
    CHECK(ev1.size() == 2);

    // Now the battle-start enemy becomes spotted through fog of war -> MUST fire CONTACT!
    units[2].is_spotted = true;
    tr.update(units, 4000);
    auto ev_spot = tr.active_events(4000);
    CHECK(ev_spot.size() == 3);
    CHECK(ev_spot[0].sev == FeedSeverity::Contact);

    // Cooldown prevents duplicate squad loss spam at t=5000, while vehicle KO triggers Critical
    units[0].veh_alive = false;
    units[1].live_men = 3; // within 8s cooldown
    tr.update(units, 5000);
    auto ev2 = tr.active_events(5000);
    CHECK(ev2.size() == 4);
    CHECK(ev2[0].sev == FeedSeverity::Critical);
    CHECK(tr.has_latest());

    // Same enemy spotted again later MUST NOT duplicate alert
    tr.update(units, 6000);
    CHECK(tr.active_events(6000).size() == 4);

    printf("  [PASS] test_battle_feed_tracker\n");
    return 0;
}

int test_comm_link_and_azimuth() {
    ++g_tests_run;
    std::vector<UnitTrackSnapshot> units;
    units.push_back({0x300, true, false, true, 4, false, false, false, 0.0f, 0.0f, 0.0f, 0, 0});
    units.push_back({0x200, true, false, true, 8, false, false, false, 50.0f, 0.0f, 0.0f, 0x300, 2});
    units.push_back({0x220, true, false, true, 8, false, false, false, 90.0f, 0.0f, 0.0f, 0x300, -1});

    std::vector<CommLinkEdge> edges;
    std::vector<uint32_t> hqs;
    build_comm_links(units, edges, hqs);
    CHECK(edges.size() == 2);
    CHECK(edges[0].in_comms == true);
    CHECK(edges[1].in_comms == false);
    CHECK(hqs.size() == 1 && hqs[0] == 0x300);

    CHECK(fabsf(compute_azimuth_deg(0.0f, 1.0f) - 0.0f) < 0.1f);
    CHECK(strcmp(azimuth_cardinal(0.0f), "N") == 0);
    CHECK(fabsf(compute_azimuth_deg(1.0f, 0.0f) - 90.0f) < 0.1f);
    CHECK(strcmp(azimuth_cardinal(90.0f), "E") == 0);

    printf("  [PASS] test_comm_link_and_azimuth\n");
    return 0;
}

int test_v140_los_optics_roles_and_history() {
    ++g_tests_run;
    // 1. Cover tier names
    CHECK(strcmp(cover_tier_name(CoverTier::Fortification), "FORTIFICATION") == 0);
    CHECK(strcmp(cover_tier_name(CoverTier::DugTrench), "DUG TRENCH") == 0);

    // 2. Building-blocked LOS (mid-path building blocks; endpoint building within 8m does NOT)
    float u[3] = {0.0f, 10.0f, 0.0f};
    float t[3] = {100.0f, 10.0f, 0.0f};
    float flat[10];
    for (float& y : flat) y = 10.0f;

    LosObstacle near_shooter{3.0f, 10.0f, 0.0f, 4.5f, 5.5f};
    auto ev_near = evaluate_terrain_los(u, t, true, 1.2f, 2.3f, 1.8f, flat, 10, &near_shooter, 1);
    CHECK(ev_near.status == LosStatus::TerrainClear);

    LosObstacle mid_bldg{50.0f, 10.0f, 1.0f, 4.5f, 5.5f};
    auto ev_bldg = evaluate_terrain_los(u, t, true, 1.2f, 2.3f, 1.8f, flat, 10, &mid_bldg, 1);
    CHECK(ev_bldg.status == LosStatus::BuildingBlocked);
    CHECK(ev_bldg.has_crest);
    CHECK(fabsf(ev_bldg.block_frac - 0.5f) < 0.05f);

    // 3. Exact milliradian calibration from ViewProj matrix (2x zoom doubles mil_px)
    float vp1x[16] = {
        4.5f, 0, 0, 0,
        0, 6.0f, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
    float vp2x[16] = {
        9.0f, 0, 0, 0,
        0, 12.0f, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
    float m1 = compute_mil_px_from_vp(vp1x, 1080.0f);
    float m2 = compute_mil_px_from_vp(vp2x, 1080.0f);
    CHECK(fabsf(m2 - 2.0f * m1) < 0.05f);

    // 4. Auto-faction optics resolution
    CHECK(resolve_optics_style(-1, kSideUssr) == 1);
    CHECK(resolve_optics_style(-1, kSideGer) == 0);
    CHECK(resolve_optics_style(2, kSideUssr) == 2);

    // 5. Commander View proximity ratio & anchor
    std::vector<Vec2XZ> pts = {{10.0f, 20.0f}};
    auto cres = clamp_commander_camera(55.0f, 20.0f, 10.0f, pts, 45.0f, 12.0f);
    CHECK(fabsf(cres.anchor_x - 10.0f) < 0.01f);
    CHECK(fabsf(cres.anchor_z - 20.0f) < 0.01f);
    CHECK(fabsf(cres.proximity_ratio - 1.0f) < 0.01f);

    // 6. Unit role labels & BattleFeedTracker history recall
    CHECK(strcmp(unit_role_label(true, 3, false), "AT GUN") == 0);
    CHECK(strcmp(unit_role_label(true, 1, false), "MG/MORTAR") == 0);
    CHECK(strcmp(unit_role_label(true, 4, false), "ARMOR") == 0);
    CHECK(strcmp(unit_role_label(false, 0, true), "HQ") == 0);

    BattleFeedTracker tr;
    std::vector<UnitTrackSnapshot> units;
    units.push_back({0x100, true, true, true, 0, true, false, false, 10, 0, 10, 0, 0, true, 3, false}); // friendly AT gun
    units.push_back({0x200, false, true, true, 0, true, false, false, 90, 0, 90, 0, -1, false, 4, false}); // unspotted enemy tank
    tr.update(units, 1000);
    tr.update(units, 2000);
    units[0].veh_alive = false;
    units[1].is_spotted = true;
    tr.update(units, 3500);
    CHECK(tr.event_history_count() == 2);
    FeedEvent h0{}, h1{};
    CHECK(tr.get_history_event(0, &h0));
    CHECK(tr.get_history_event(1, &h1));
    CHECK(h0.text.find("ENEMY ARMOR") != std::string::npos);
    CHECK(h1.text.find("AT GUN") != std::string::npos);

    printf("  [PASS] test_v140_los_optics_roles_and_history\n");
    return 0;
}

int test_armor_aspect_angle() {
    ++g_tests_run;
    // Dead ahead (+Z) -> 0 deg FRONT
    float d0 = compute_aspect_angle_deg(0.0f, 1.0f, 0.0f, 500.0f);
    CHECK(fabsf(d0 - 0.0f) < 0.01f);
    CHECK(strcmp(classify_armor_aspect(d0), "FRONT") == 0);

    // 45 deg diagonal -> OBLIQUE
    float d45 = compute_aspect_angle_deg(0.0f, 1.0f, 100.0f, 100.0f);
    CHECK(fabsf(d45 - 45.0f) < 0.1f);
    CHECK(strcmp(classify_armor_aspect(d45), "OBLIQUE") == 0);

    // 90 deg broadside -> FLANK
    float d90 = compute_aspect_angle_deg(0.0f, 1.0f, 200.0f, 0.0f);
    CHECK(fabsf(d90 - 90.0f) < 0.1f);
    CHECK(strcmp(classify_armor_aspect(d90), "FLANK") == 0);

    // 180 deg behind -> REAR
    float d180 = compute_aspect_angle_deg(0.0f, 1.0f, 0.0f, -200.0f);
    CHECK(fabsf(d180 - 180.0f) < 0.1f);
    CHECK(strcmp(classify_armor_aspect(d180), "REAR") == 0);

    // Zero-length safety
    CHECK(compute_aspect_angle_deg(0.0f, 0.0f, 10.0f, 0.0f) == 0.0f);
    CHECK(compute_aspect_angle_deg(0.0f, 1.0f, 0.0f, 0.0f) == 0.0f);

    printf("  [PASS] test_armor_aspect_angle\n");
    return 0;
}

int test_ring_distances_and_elev_profile() {
    ++g_tests_run;

    auto r1 = parse_ring_distances("600, 100, 250, 250, 99999, -5, 400");
    CHECK(r1.size() == 4);
    CHECK(fabsf(r1[0] - 100.0f) < 0.01f);
    CHECK(fabsf(r1[1] - 250.0f) < 0.01f);
    CHECK(fabsf(r1[2] - 400.0f) < 0.01f);
    CHECK(fabsf(r1[3] - 600.0f) < 0.01f);

    auto r2 = parse_ring_distances("invalid, 5, 9999");
    CHECK(r2.size() == 4 && fabsf(r2[0] - 250.0f) < 0.01f && fabsf(r2[3] - 1500.0f) < 0.01f);

    std::vector<float> flat = {10.0f, 10.2f, 10.1f, 10.0f};
    auto pflat = build_los_elevation_profile(flat, 11.6f, 11.8f);
    CHECK(pflat.span_m >= 4.0f);
    CHECK(pflat.norm_terrain.size() == 4);
    for (float n : pflat.norm_terrain) CHECK(n >= 0.0f && n <= 1.0f);

    std::vector<float> ridge = {10.0f, 18.0f, 12.0f};
    auto pridge = build_los_elevation_profile(ridge, 11.6f, 13.8f);
    CHECK(pridge.span_m >= 7.9f);
    CHECK(pridge.norm_terrain[1] > pridge.norm_start_y);
    CHECK(pridge.norm_terrain[1] > pridge.norm_end_y);

    printf("  [PASS] test_ring_distances_and_elev_profile\n");
    return 0;
}

int test_plugin_dll_load() {
    ++g_tests_run;
    HMODULE mod = LoadLibraryW(L"build\\gtmf_tactical_qol.dll");
    CHECK(mod != nullptr);
    auto init_fn = reinterpret_cast<GtmfPluginInitFn>(GetProcAddress(mod, "gtmf_plugin_init"));
    CHECK(init_fn != nullptr);
    FreeLibrary(mod);
    printf("  [PASS] test_plugin_dll_load\n");
    return 0;
}

int test_unit_state() {
    // Regression: +0x3B0 is the unit's LEAD element. For a rifle squad that is a soldier, which must not
    // classify the squad as a vehicle; and vt[0xD0]/[0xD8] are type checks, never "alive".
    using namespace gtmf::unit_state;
    struct Obj { void** vt; float hp; };
    struct F {
        static uint8_t __fastcall yes(void*) { return 1; }
        static uint8_t __fastcall no(void*) { return 0; }
        static float __fastcall hp(void* o) { return static_cast<Obj*>(o)->hp; }
    };
    static void* soldier_vt[0x200 / 8] = {};
    static void* techn_vt[0x200 / 8] = {};
    soldier_vt[0xD0 / 8] = reinterpret_cast<void*>(&F::yes); soldier_vt[0xD8 / 8] = reinterpret_cast<void*>(&F::no);
    techn_vt[0xD0 / 8]   = reinterpret_cast<void*>(&F::no);  techn_vt[0xD8 / 8]   = reinterpret_cast<void*>(&F::yes);
    soldier_vt[0x180 / 8] = techn_vt[0x180 / 8] = reinterpret_cast<void*>(&F::hp);
    Obj soldier{soldier_vt, 1.0f}, tank{techn_vt, 0.8f}, wreck{techn_vt, 0.0f};

    alignas(8) uint8_t du[0x400] = {};
    auto set = [&](size_t off, void* p) { *reinterpret_cast<void**>(du + off) = p; };
    bool ok = unit_vehicle(du) == nullptr;
    set(0x3B0, &soldier); ok = ok && unit_vehicle(du) == nullptr;
    set(0x3B0, &tank);    ok = ok && unit_vehicle(du) == &tank;
    set(0x3B0, &soldier); set(0x40, &tank); ok = ok && unit_vehicle(du) == &tank;
    ok = ok && is_effective(&soldier) && is_effective(&tank) && !is_effective(&wreck);
    if (!ok) { printf("  [FAIL] test_unit_state\n"); return 1; }
    printf("  [PASS] test_unit_state\n");
    return 0;
}

int test_game_build_guard() {
    ++g_tests_run;
    using namespace gtmf::game_build;
    static uint8_t img[16][0x400];
    const size_t n = sizeof(kSupported) / sizeof(kSupported[0]);
    auto make = [&](size_t i, uint32_t stamp) {
        IMAGE_DOS_HEADER dos{}; dos.e_magic = IMAGE_DOS_SIGNATURE; dos.e_lfanew = 0x80;
        IMAGE_NT_HEADERS64 nt{}; nt.Signature = IMAGE_NT_SIGNATURE; nt.FileHeader.TimeDateStamp = stamp;
        memcpy(img[i], &dos, sizeof(dos)); memcpy(img[i] + 0x80, &nt, sizeof(nt));
    };
    auto find = [&](const char* name) -> const void* {
        for (size_t i = 0; i < n; ++i) if (strcmp(kSupported[i].name, name) == 0) return img[i];
        return nullptr;
    };
    for (size_t i = 0; i < n; ++i) make(i, kSupported[i].stamp);
    CHECK(check(find).ok);
    // Any single different module must disable the mod.
    for (size_t i = 0; i < n; ++i) {
        make(i, kSupported[i].stamp + 1);
        auto r = check(find);
        CHECK(!r.ok && strcmp(r.module, kSupported[i].name) == 0 && r.found == kSupported[i].stamp + 1);
        make(i, kSupported[i].stamp);
    }
    CHECK(!check([](const char*) -> const void* { return nullptr; }).ok);
    static const uint8_t junk[0x400] = {};
    CHECK(pe_stamp(junk) == 0);
    printf("  [PASS] test_game_build_guard\n");
    return 0;
}

} // namespace

int main() {
    printf("Running gtmf-tactical-qol test suites...\n");
    if (test_mat4_and_projection() != 0) return 1;
    if (test_game_build_guard() != 0) return 1;
    if (test_unit_state() != 0) return 1;
    if (test_terrain_los_and_hulldown() != 0) return 1;
    if (test_cover_classification_and_dedup() != 0) return 1;
    if (test_hook_chaining() != 0) return 1;
    if (test_ui_layout_and_hit_testing() != 0) return 1;
    if (test_commander_view_clamping() != 0) return 1;
    if (test_battle_feed_tracker() != 0) return 1;
    if (test_comm_link_and_azimuth() != 0) return 1;
    if (test_v140_los_optics_roles_and_history() != 0) return 1;
    if (test_armor_aspect_angle() != 0) return 1;
    if (test_ring_distances_and_elev_profile() != 0) return 1;
    if (test_plugin_dll_load() != 0) return 1;
    printf("All %d test suites PASSED.\n", g_tests_run);
    return 0;
}
