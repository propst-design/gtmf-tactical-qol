#pragma once
#include <algorithm>
#include <cstdint>

namespace gtmf::qol {

inline float compute_ui_scale(float sh) {
    if (sh <= 0.0f) return 1.0f;
    return (std::max)(0.85f, (std::min)(1.75f, sh / 1080.0f));
}

struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const {
        return w > 0.0f && h > 0.0f && px >= x && px < (x + w) && py >= y && py < (y + h);
    }
};

enum class UiButtonId : uint8_t {
    None = 0,
    Collapse,
    Cover,
    Los,
    Rings,
    Comms,
    Drawer,
    NatCover,
    CamPins,
    Optics,
    OpticsNight,
    CmdView,
    BattleFeed,
    PrevCam,
    CmdHop,
    CamJump1,
    CamJump2,
    CamJump3,
    CamJump4,
    CamSet1,
    CamSet2,
    CamSet3,
    CamSet4,
    FeedRow0,
    FeedRow1,
    FeedRow2,
    FeedRow3,
};

struct ToolbarLayout {
    bool   collapsed       = false;
    bool   drawer_open     = false;
    int    feed_row_count  = 0;
    float  ui_scale        = 1.0f;
    UiRect toolbar_bounds;
    UiRect drawer_bounds;
    UiRect feed_bounds;
    UiRect drag_handle;

    UiRect btn_collapse; // Acts as expand ("QOL") when collapsed, "-" when expanded
    UiRect btn_cover;
    UiRect btn_los;
    UiRect btn_rings;
    UiRect btn_comms;
    UiRect btn_drawer;

    UiRect btn_nat_cover;
    UiRect btn_cam_pins;
    UiRect btn_optics;
    UiRect btn_optics_night;
    UiRect btn_cmd_view;
    UiRect btn_battle_feed;
    UiRect btn_prev_cam;
    UiRect btn_cmd_hop;
    UiRect btn_cam_jump[4];
    UiRect btn_cam_set[4];
    UiRect btn_feed[4];
};

inline ToolbarLayout compute_toolbar_layout(float sw, float sh, bool collapsed, bool drawer_open,
                                            int active_feed_rows = 0,
                                            int toolbar_x_permil = -1, int toolbar_y_permil = -1) {
    ToolbarLayout lay{};
    const float s = compute_ui_scale(sh);
    lay.ui_scale    = s;
    lay.collapsed   = collapsed;
    lay.drawer_open = !collapsed && drawer_open;
    if (active_feed_rows < 0) active_feed_rows = 0;
    if (active_feed_rows > 4) active_feed_rows = 4;
    lay.feed_row_count = active_feed_rows;

    constexpr float kSafeMinX = 184.0f;
    const float     kSafeMaxX = sw - 60.0f;
    constexpr float kSafeMinY = 54.0f;
    const float     kSafeMaxY = sh - 130.0f;

    const float bar_h = 24.0f * s;
    const float gap   = 4.0f * s;
    const float bar_w = collapsed ? (48.0f * s) : (340.0f * s);

    float bx = kSafeMaxX - 6.0f - bar_w;
    float by = 56.0f;
    if (toolbar_x_permil >= 0 && toolbar_y_permil >= 0) {
        float fx = (std::max)(0, (std::min)(1000, toolbar_x_permil)) / 1000.0f;
        float fy = (std::max)(0, (std::min)(1000, toolbar_y_permil)) / 1000.0f;
        float span_x = (std::max)(0.0f, (kSafeMaxX - bar_w) - kSafeMinX);
        float span_y = (std::max)(0.0f, (kSafeMaxY - bar_h) - kSafeMinY);
        bx = kSafeMinX + fx * span_x;
        by = kSafeMinY + fy * span_y;
    } else {
        bx = (std::max)(kSafeMinX, (std::min)(kSafeMaxX - bar_w, bx));
        by = (std::max)(kSafeMinY, (std::min)(kSafeMaxY - bar_h, by));
    }
    lay.toolbar_bounds = {bx, by, bar_w, bar_h};
    lay.drag_handle    = lay.toolbar_bounds;

    // Battle Event Feed (top-left safe zone, clear of left info panel x < 180 and top bar y < 52)
    if (active_feed_rows > 0) {
        constexpr float kFeedX    = 188.0f;
        constexpr float kFeedY    = 60.0f;
        float max_w_before_bar    = (toolbar_x_permil < 0) ? (std::max)(200.0f, bx - 196.0f) : (272.0f * s);
        const float feed_w        = (std::min)(272.0f * s, max_w_before_bar);
        const float feed_row_h    = 24.0f * s;
        const float feed_gap      = 4.0f * s;
        for (int i = 0; i < active_feed_rows; ++i) {
            float ry = kFeedY + static_cast<float>(i) * (feed_row_h + feed_gap);
            lay.btn_feed[i] = {kFeedX, ry, feed_w, feed_row_h};
        }
        float total_h = static_cast<float>(active_feed_rows) * (feed_row_h + feed_gap) - feed_gap;
        lay.feed_bounds = {kFeedX, kFeedY, feed_w, total_h};
    }

    if (collapsed) {
        lay.btn_collapse = lay.toolbar_bounds;
        return lay;
    }

    const float w_cover  = 62.0f * s;
    const float w_los    = 46.0f * s;
    const float w_rings  = 54.0f * s;
    const float w_comms  = 58.0f * s;
    const float w_drawer = 76.0f * s;
    const float w_coll   = 24.0f * s;

    float cx = bx;
    lay.btn_cover    = {cx, by, w_cover,  bar_h}; cx += w_cover  + gap;
    lay.btn_los      = {cx, by, w_los,    bar_h}; cx += w_los    + gap;
    lay.btn_rings    = {cx, by, w_rings,  bar_h}; cx += w_rings  + gap;
    lay.btn_comms    = {cx, by, w_comms,  bar_h}; cx += w_comms  + gap;
    lay.btn_drawer   = {cx, by, w_drawer, bar_h}; cx += w_drawer + gap;
    lay.btn_collapse = {cx, by, w_coll,   bar_h};

    if (lay.drawer_open) {
        const float drawer_h = 272.0f * s;
        float drawer_y = by + bar_h + gap;
        if (drawer_y + drawer_h > kSafeMaxY) {
            drawer_y = (std::max)(kSafeMinY, by - drawer_h - gap);
        }
        lay.drawer_bounds = {bx, drawer_y, bar_w, drawer_h};

        const float pad   = 10.0f * s;
        const float btn_h = 24.0f * s;
        const float bgap  = 5.0f * s;
        const float w3    = (bar_w - pad * 2.0f - bgap * 2.0f) / 3.0f;

        // Row 1: NAT COVER | CAM PINS | OPTICS
        float row1_y = drawer_y + 10.0f * s;
        lay.btn_nat_cover = {bx + pad, row1_y, w3, btn_h};
        lay.btn_cam_pins  = {bx + pad + w3 + bgap, row1_y, w3, btn_h};
        lay.btn_optics    = {bx + pad + (w3 + bgap) * 2.0f, row1_y, w3, btn_h};

        // Row 2: NIGHT RET | CMD VIEW | BATTLE FEED
        float row2_y = row1_y + 28.0f * s;
        lay.btn_optics_night = {bx + pad, row2_y, w3, btn_h};
        lay.btn_cmd_view     = {bx + pad + w3 + bgap, row2_y, w3, btn_h};
        lay.btn_battle_feed  = {bx + pad + (w3 + bgap) * 2.0f, row2_y, w3, btn_h};

        // Row 3: BACK CAM [ALT+B] | HOP HQ [ALT+H]
        float row3_y = row2_y + 28.0f * s;
        float w2 = (bar_w - pad * 2.0f - bgap) * 0.5f;
        lay.btn_prev_cam = {bx + pad, row3_y, w2, 22.0f * s};
        lay.btn_cmd_hop  = {bx + pad + w2 + bgap, row3_y, w2, 22.0f * s};

        // 4 rows of [CAM i (jump)] + [SET]
        float list_y = row3_y + 42.0f * s;
        float row_h  = 22.0f * s;
        float row_g  = 4.0f * s;
        float set_w  = 60.0f * s;
        float jump_w = bar_w - pad * 2.0f - set_w - 6.0f * s;
        for (int i = 0; i < 4; ++i) {
            float ry = list_y + static_cast<float>(i) * (row_h + row_g);
            lay.btn_cam_jump[i] = {bx + pad, ry, jump_w, row_h};
            lay.btn_cam_set[i]  = {bx + pad + jump_w + 6.0f * s, ry, set_w, row_h};
        }
    }

    return lay;
}

inline bool point_in_ui(const ToolbarLayout& lay, float mx, float my) {
    if (lay.toolbar_bounds.contains(mx, my)) return true;
    if (lay.drawer_open && lay.drawer_bounds.contains(mx, my)) return true;
    for (int i = 0; i < lay.feed_row_count; ++i) {
        if (lay.btn_feed[i].contains(mx, my)) return true;
    }
    return false;
}

inline UiButtonId hit_test_button(const ToolbarLayout& lay, float mx, float my) {
    for (int i = 0; i < lay.feed_row_count; ++i) {
        if (lay.btn_feed[i].contains(mx, my)) {
            return static_cast<UiButtonId>(static_cast<uint8_t>(UiButtonId::FeedRow0) + i);
        }
    }

    if (lay.btn_collapse.contains(mx, my)) return UiButtonId::Collapse;
    if (lay.collapsed) return UiButtonId::None;

    if (lay.btn_cover.contains(mx, my))  return UiButtonId::Cover;
    if (lay.btn_los.contains(mx, my))    return UiButtonId::Los;
    if (lay.btn_rings.contains(mx, my))  return UiButtonId::Rings;
    if (lay.btn_comms.contains(mx, my))  return UiButtonId::Comms;
    if (lay.btn_drawer.contains(mx, my)) return UiButtonId::Drawer;

    if (lay.drawer_open) {
        if (lay.btn_nat_cover.contains(mx, my))    return UiButtonId::NatCover;
        if (lay.btn_cam_pins.contains(mx, my))     return UiButtonId::CamPins;
        if (lay.btn_optics.contains(mx, my))       return UiButtonId::Optics;
        if (lay.btn_optics_night.contains(mx, my)) return UiButtonId::OpticsNight;
        if (lay.btn_cmd_view.contains(mx, my))     return UiButtonId::CmdView;
        if (lay.btn_battle_feed.contains(mx, my))  return UiButtonId::BattleFeed;
        if (lay.btn_prev_cam.contains(mx, my))     return UiButtonId::PrevCam;
        if (lay.btn_cmd_hop.contains(mx, my))      return UiButtonId::CmdHop;
        for (int i = 0; i < 4; ++i) {
            if (lay.btn_cam_jump[i].contains(mx, my)) {
                return static_cast<UiButtonId>(static_cast<uint8_t>(UiButtonId::CamJump1) + i);
            }
            if (lay.btn_cam_set[i].contains(mx, my)) {
                return static_cast<UiButtonId>(static_cast<uint8_t>(UiButtonId::CamSet1) + i);
            }
        }
    }
    return UiButtonId::None;
}

} // namespace gtmf::qol
