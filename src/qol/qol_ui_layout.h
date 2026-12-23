#pragma once
#include <cstdint>

namespace gtmf::qol {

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
    CmdView,
    BattleFeed,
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
    UiRect toolbar_bounds;
    UiRect drawer_bounds;
    UiRect feed_bounds;

    UiRect btn_collapse; // Acts as expand ("QOL") when collapsed, "-" when expanded
    UiRect btn_cover;
    UiRect btn_los;
    UiRect btn_rings;
    UiRect btn_comms;
    UiRect btn_drawer;

    UiRect btn_nat_cover;
    UiRect btn_cam_pins;
    UiRect btn_optics;
    UiRect btn_cmd_view;
    UiRect btn_battle_feed;
    UiRect btn_cam_jump[4];
    UiRect btn_cam_set[4];
    UiRect btn_feed[4];
};

inline ToolbarLayout compute_toolbar_layout(float sw, float sh, bool collapsed, bool drawer_open,
                                            int active_feed_rows = 0) {
    (void)sh;
    ToolbarLayout lay{};
    lay.collapsed   = collapsed;
    lay.drawer_open = !collapsed && drawer_open;
    if (active_feed_rows < 0) active_feed_rows = 0;
    if (active_feed_rows > 4) active_feed_rows = 4;
    lay.feed_row_count = active_feed_rows;

    // Battle Event Feed (top-left safe zone, clear of left info panel x < 180 and top bar y < 52)
    if (active_feed_rows > 0) {
        constexpr float kFeedX    = 188.0f;
        constexpr float kFeedY    = 60.0f;
        constexpr float kFeedW    = 272.0f;
        constexpr float kFeedRowH = 24.0f;
        constexpr float kFeedGap  = 4.0f;
        for (int i = 0; i < active_feed_rows; ++i) {
            float ry = kFeedY + static_cast<float>(i) * (kFeedRowH + kFeedGap);
            lay.btn_feed[i] = {kFeedX, ry, kFeedW, kFeedRowH};
        }
        float total_h = static_cast<float>(active_feed_rows) * (kFeedRowH + kFeedGap) - kFeedGap;
        lay.feed_bounds = {kFeedX, kFeedY, kFeedW, total_h};
    }

    constexpr float kRightMargin = 66.0f;
    constexpr float kTopY        = 56.0f;
    constexpr float kBarH        = 24.0f;
    constexpr float kGap         = 4.0f;

    if (collapsed) {
        constexpr float kCollapsedW = 48.0f;
        float x = sw - kRightMargin - kCollapsedW;
        lay.toolbar_bounds = {x, kTopY, kCollapsedW, kBarH};
        lay.btn_collapse   = lay.toolbar_bounds;
        return lay;
    }

    // Expanded compact bar (total 340px):
    //   COVER (62) + 4 + LOS (46) + 4 + RINGS (54) + 4 + COMMS (58) + 4 + MORE (76) + 4 + [-] (24) = 340px
    constexpr float kBarW     = 340.0f;
    constexpr float kCoverW   = 62.0f;
    constexpr float kLosW     = 46.0f;
    constexpr float kRingsW   = 54.0f;
    constexpr float kCommsW   = 58.0f;
    constexpr float kDrawerW  = 76.0f;
    constexpr float kCollW    = 24.0f;

    float bx = sw - kRightMargin - kBarW;
    lay.toolbar_bounds = {bx, kTopY, kBarW, kBarH};

    float cx = bx;
    lay.btn_cover    = {cx, kTopY, kCoverW,  kBarH}; cx += kCoverW + kGap;
    lay.btn_los      = {cx, kTopY, kLosW,    kBarH}; cx += kLosW + kGap;
    lay.btn_rings    = {cx, kTopY, kRingsW,  kBarH}; cx += kRingsW + kGap;
    lay.btn_comms    = {cx, kTopY, kCommsW,  kBarH}; cx += kCommsW + kGap;
    lay.btn_drawer   = {cx, kTopY, kDrawerW, kBarH}; cx += kDrawerW + kGap;
    lay.btn_collapse = {cx, kTopY, kCollW,   kBarH};

    if (lay.drawer_open) {
        constexpr float kDrawerY = kTopY + kBarH + 4.0f; // 84px
        constexpr float kDrawerH = 242.0f;
        lay.drawer_bounds = {bx, kDrawerY, kBarW, kDrawerH};

        float pad = 10.0f;
        float row1_y = kDrawerY + 10.0f;
        float w3 = (kBarW - pad * 2.0f - 10.0f) / 3.0f;
        lay.btn_nat_cover = {bx + pad, row1_y, w3, 24.0f};
        lay.btn_cam_pins  = {bx + pad + w3 + 5.0f, row1_y, w3, 24.0f};
        lay.btn_optics    = {bx + pad + (w3 + 5.0f) * 2.0f, row1_y, w3, 24.0f};

        float row2_y = row1_y + 28.0f;
        float w2 = (kBarW - pad * 2.0f - 6.0f) * 0.5f;
        lay.btn_cmd_view    = {bx + pad, row2_y, w2, 24.0f};
        lay.btn_battle_feed = {bx + pad + w2 + 6.0f, row2_y, w2, 24.0f};

        // 4 rows of [CAM i (jump)] + [SET]
        float list_y = row2_y + 46.0f;
        float row_h  = 22.0f;
        float row_g  = 4.0f;
        float set_w  = 60.0f;
        float jump_w = kBarW - pad * 2.0f - set_w - 6.0f;
        for (int i = 0; i < 4; ++i) {
            float ry = list_y + static_cast<float>(i) * (row_h + row_g);
            lay.btn_cam_jump[i] = {bx + pad, ry, jump_w, row_h};
            lay.btn_cam_set[i]  = {bx + pad + jump_w + 6.0f, ry, set_w, row_h};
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
        if (lay.btn_nat_cover.contains(mx, my))   return UiButtonId::NatCover;
        if (lay.btn_cam_pins.contains(mx, my))    return UiButtonId::CamPins;
        if (lay.btn_optics.contains(mx, my))      return UiButtonId::Optics;
        if (lay.btn_cmd_view.contains(mx, my))    return UiButtonId::CmdView;
        if (lay.btn_battle_feed.contains(mx, my)) return UiButtonId::BattleFeed;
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
