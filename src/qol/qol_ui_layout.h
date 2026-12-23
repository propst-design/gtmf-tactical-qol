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
    Drawer,
    NatCover,
    CamPins,
    CamJump1,
    CamJump2,
    CamJump3,
    CamJump4,
    CamSet1,
    CamSet2,
    CamSet3,
    CamSet4,
};

struct ToolbarLayout {
    bool   collapsed   = false;
    bool   drawer_open = false;
    UiRect toolbar_bounds;
    UiRect drawer_bounds;

    UiRect btn_collapse; // Acts as expand ("QOL") when collapsed, "-" when expanded
    UiRect btn_cover;
    UiRect btn_los;
    UiRect btn_rings;
    UiRect btn_drawer;

    UiRect btn_nat_cover;
    UiRect btn_cam_pins;
    UiRect btn_cam_jump[4];
    UiRect btn_cam_set[4];
};

inline ToolbarLayout compute_toolbar_layout(float sw, float sh, bool collapsed, bool drawer_open) {
    (void)sh;
    ToolbarLayout lay{};
    lay.collapsed   = collapsed;
    lay.drawer_open = !collapsed && drawer_open;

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

    // Expanded compact bar:
    //   COVER (64) + 4 + LOS (48) + 4 + RINGS (56) + 4 + CAMS (68) + 4 + [-] (24) = 276px
    // Or padded nicely to 286px total width
    constexpr float kBarW     = 286.0f;
    constexpr float kCoverW   = 66.0f;
    constexpr float kLosW     = 50.0f;
    constexpr float kRingsW   = 58.0f;
    constexpr float kDrawerW  = 72.0f;
    constexpr float kCollW    = 24.0f; // 66+4+50+4+58+4+72+4+24 = 286px

    float bx = sw - kRightMargin - kBarW;
    lay.toolbar_bounds = {bx, kTopY, kBarW, kBarH};

    float cx = bx;
    lay.btn_cover    = {cx, kTopY, kCoverW, kBarH};  cx += kCoverW + kGap;
    lay.btn_los      = {cx, kTopY, kLosW, kBarH};    cx += kLosW + kGap;
    lay.btn_rings    = {cx, kTopY, kRingsW, kBarH};  cx += kRingsW + kGap;
    lay.btn_drawer   = {cx, kTopY, kDrawerW, kBarH}; cx += kDrawerW + kGap;
    lay.btn_collapse = {cx, kTopY, kCollW, kBarH};

    if (lay.drawer_open) {
        constexpr float kDrawerY = kTopY + kBarH + 4.0f; // 84px
        constexpr float kDrawerH = 204.0f;
        lay.drawer_bounds = {bx, kDrawerY, kBarW, kDrawerH};

        float pad = 10.0f;
        float half_w = (kBarW - pad * 2.0f - 6.0f) * 0.5f;
        float row1_y = kDrawerY + 10.0f;
        lay.btn_nat_cover = {bx + pad, row1_y, half_w, 24.0f};
        lay.btn_cam_pins  = {bx + pad + half_w + 6.0f, row1_y, half_w, 24.0f};

        // 4 rows of [CAM i (jump)] + [SET]
        float list_y = row1_y + 46.0f;
        float row_h  = 22.0f;
        float row_g  = 4.0f;
        float set_w  = 58.0f;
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
    return false;
}

inline UiButtonId hit_test_button(const ToolbarLayout& lay, float mx, float my) {
    if (lay.btn_collapse.contains(mx, my)) return UiButtonId::Collapse;
    if (lay.collapsed) return UiButtonId::None;

    if (lay.btn_cover.contains(mx, my))  return UiButtonId::Cover;
    if (lay.btn_los.contains(mx, my))    return UiButtonId::Los;
    if (lay.btn_rings.contains(mx, my))  return UiButtonId::Rings;
    if (lay.btn_drawer.contains(mx, my)) return UiButtonId::Drawer;

    if (lay.drawer_open) {
        if (lay.btn_nat_cover.contains(mx, my)) return UiButtonId::NatCover;
        if (lay.btn_cam_pins.contains(mx, my))  return UiButtonId::CamPins;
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
