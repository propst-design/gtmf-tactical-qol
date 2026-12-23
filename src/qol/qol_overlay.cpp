#include "qol_overlay.h"
#include "qol_engine.h"
#include "qol_ui_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace gtmf::qol_overlay {

namespace {

bool in_safe_hud_rect(float sx, float sy, float sw, float sh) {
    return sx >= 184.0f && sx <= (sw - 60.0f) && sy >= 54.0f && sy <= (sh - 130.0f);
}

void draw_diamond(const GtmfOverlayDrawV1* d, float cx, float cy, float r, float thick,
                  float cr, float cg, float cb, float ca, bool filled_core) {
    d->push_line(cx, cy - r, cx + r, cy, thick, cr, cg, cb, ca);
    d->push_line(cx + r, cy, cx, cy + r, thick, cr, cg, cb, ca);
    d->push_line(cx, cy + r, cx - r, cy, thick, cr, cg, cb, ca);
    d->push_line(cx - r, cy, cx, cy - r, thick, cr, cg, cb, ca);
    if (filled_core) {
        float ir = r * 0.42f;
        d->push_tri(cx, cy - ir, cx + ir, cy, cx, cy + ir, cr, cg, cb, ca * 0.90f);
        d->push_tri(cx, cy - ir, cx, cy + ir, cx - ir, cy, cr, cg, cb, ca * 0.90f);
    }
}

void draw_cross_x(const GtmfOverlayDrawV1* d, float cx, float cy, float r, float thick,
                  float cr, float cg, float cb, float ca) {
    d->push_line(cx - r, cy - r, cx + r, cy + r, thick, cr, cg, cb, ca);
    d->push_line(cx - r, cy + r, cx + r, cy - r, thick, cr, cg, cb, ca);
}

void draw_ui_btn(const GtmfOverlayDrawV1* d, const qol::UiRect& r, const char* label,
                 bool active, bool hovered, bool pressed, bool disabled,
                 float ar, float ag, float ab) {
    // Drop shadow
    d->push_rect(r.x + 1.5f, r.y + 1.5f, r.w, r.h, 0.0f, 0.0f, 0.0f, 0.48f);

    float bg_r = active ? ar * 0.28f : (hovered ? 0.14f : 0.06f);
    float bg_g = active ? ag * 0.28f : (hovered ? 0.17f : 0.08f);
    float bg_b = active ? ab * 0.28f : (hovered ? 0.15f : 0.07f);
    if (pressed && !disabled) {
        bg_r += 0.08f; bg_g += 0.09f; bg_b += 0.07f;
    }
    d->push_rect(r.x, r.y, r.w, r.h, bg_r, bg_g, bg_b, disabled ? 0.65f : 0.92f);

    float br = (active || hovered) ? ar : 0.34f;
    float bg = (active || hovered) ? ag : 0.40f;
    float bb = (active || hovered) ? ab : 0.32f;
    float ba = disabled ? 0.28f : (active ? 0.96f : (hovered ? 0.88f : 0.60f));
    d->push_border(r.x, r.y, r.w, r.h, (active || hovered) ? 1.4f : 1.0f, br, bg, bb, ba);

    if (active && !disabled) {
        d->push_rect(r.x, r.y, r.w, 2.0f, ar, ag, ab, 0.98f);
    }

    float tr = disabled ? 0.46f : ((active || hovered) ? 0.98f : 0.86f);
    float tg = disabled ? 0.48f : ((active || hovered) ? 0.98f : 0.89f);
    float tb = disabled ? 0.44f : ((active || hovered) ? 0.92f : 0.82f);
    d->push_text_centered(r.x, r.y, r.w, r.h, 1.02f, label, tr, tg, tb, disabled ? 0.60f : 0.96f);
}

} // namespace

void render_world_overlay(const GtmfOverlayDrawV1* d, bool is_tacgame) {
    if (!d || !is_tacgame) return;
    qol::set_screen_dims(d->screen_w, d->screen_h);
    auto snap = qol::get_render_snapshot();
    if (!snap.master_enabled || !snap.has_cam) return;

    const float sw = d->screen_w;
    const float sh = d->screen_h;

    // 1. Camera Bookmark subtle world pins
    if (!snap.map_open && snap.bookmarks_enabled && snap.show_world_markers) {
        for (int i = 0; i < 4; ++i) {
            const auto& bm = snap.bookmarks[i];
            if (!bm.saved) continue;
            float sx = 0.0f, sy = 0.0f;
            if (!d->project_world(bm.x, bm.y + 1.8f, bm.z, &sx, &sy)) continue;
            if (!in_safe_hud_rect(sx, sy, sw, sh)) continue;
            draw_diamond(d, sx, sy, 5.0f, 1.2f, 0.72f, 0.82f, 0.76f, 0.55f, false);
            char lbl[16];
            snprintf(lbl, sizeof(lbl), "CAM %d", i + 1);
            d->push_text(sx + 8.0f, sy - 4.0f, 0.95f, lbl, 0.80f, 0.88f, 0.82f, 0.65f);
        }
    }

    // 2. Cover & Entrenchment Inspector
    if (!snap.map_open && snap.cover_on && snap.has_cover_anchor) {
        for (const auto& c : snap.cover_slots) {
            float sx = 0.0f, sy = 0.0f;
            if (!d->project_world(c.x, c.y + 0.45f, c.z, &sx, &sy)) continue;
            if (!in_safe_hud_rect(sx, sy, sw, sh)) continue;

            float a = c.fade;
            switch (c.tier) {
                case qol::CoverTier::Fortification:
                    draw_diamond(d, sx, sy, 6.0f, 1.6f, 0.22f, 0.90f, 0.48f, 0.92f * a, true);
                    break;
                case qol::CoverTier::DugTrench:
                    draw_diamond(d, sx, sy, 5.2f, 1.5f, 0.28f, 0.84f, 0.78f, 0.88f * a, false);
                    break;
                case qol::CoverTier::Building:
                    d->push_border(sx - 4.5f, sy - 4.5f, 9.0f, 9.0f, 1.4f, 0.42f, 0.72f, 0.96f, 0.88f * a);
                    break;
                case qol::CoverTier::Crater:
                    d->push_ring(sx, sy, 4.8f, 1.4f, 12, 0.94f, 0.72f, 0.28f, 0.86f * a);
                    break;
                case qol::CoverTier::Natural:
                default:
                    d->push_rect(sx - 2.0f, sy - 2.0f, 4.0f, 4.0f, 0.72f, 0.76f, 0.52f, 0.62f * a);
                    break;
            }
        }

        if (snap.show_legend) {
            char leg[128];
            snprintf(leg, sizeof(leg), "COVER [%zu]  FORT  TRENCH  BLDG  CRATER%s",
                     snap.cover_slots.size(), snap.show_natural_cover ? "  NAT" : "");
            d->push_pill_tag(sw * 0.5f, sh - 144.0f, 1.00f, leg, 0.28f, 0.84f, 0.78f, 0.90f);
        }
    }

    // 3. Rangefinder, Terrain LOS & Range Rings
    if (!snap.map_open && snap.range_on && snap.has_unit) {
        // 3a. Terrain-draped range rings (dashed)
        if (snap.rings_on) {
            for (size_t ri = 0; ri < snap.rings.size(); ++ri) {
                const auto& ring = snap.rings[ri];
                if (ring.pts.size() < 2) continue;
                bool is_km = (ring.radius_m >= 999.0f);
                float rr = is_km ? 0.94f : 0.74f;
                float rg = is_km ? 0.78f : 0.80f;
                float rb = is_km ? 0.34f : 0.68f;
                float ra = is_km ? 0.42f : 0.30f;

                float best_x = 0.0f, best_y = sh;
                bool  has_label_pt = false;
                for (size_t s = 0; s + 1 < ring.pts.size(); s += 2) {
                    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
                    if (!d->project_world(ring.pts[s].x, ring.pts[s].y, ring.pts[s].z, &x0, &y0)) continue;
                    if (!d->project_world(ring.pts[s + 1].x, ring.pts[s + 1].y, ring.pts[s + 1].z, &x1, &y1)) continue;
                    if (!in_safe_hud_rect(x0, y0, sw, sh) && !in_safe_hud_rect(x1, y1, sw, sh)) continue;
                    d->push_line(x0, y0, x1, y1, 1.3f, rr, rg, rb, ra);
                    if (in_safe_hud_rect(x0, y0, sw, sh) && y0 < best_y && y0 > 70.0f) {
                        best_x = x0;
                        best_y = y0;
                        has_label_pt = true;
                    }
                }
                if (has_label_pt) {
                    char rtxt[16];
                    if (ring.radius_m >= 1000.0f) {
                        snprintf(rtxt, sizeof(rtxt), "%.1fKM", ring.radius_m * 0.001f);
                    } else {
                        snprintf(rtxt, sizeof(rtxt), "%dM", static_cast<int>(ring.radius_m));
                    }
                    d->push_pill_tag(best_x, best_y - 8.0f, 0.90f, rtxt, rr, rg, rb, 0.78f);
                }
            }
        }

        // 3b. Sightline & Hull-Down / Crest marker
        if (snap.has_los && snap.los_path.size() >= 2) {
            const float block_f = snap.los.block_frac;
            const size_t nseg = snap.los_path.size() - 1;
            for (size_t i = 0; i < nseg; ++i) {
                float seg_t = (static_cast<float>(i) + 0.5f) / static_cast<float>(nseg);
                float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
                if (!d->project_world(snap.los_path[i].x, snap.los_path[i].y, snap.los_path[i].z, &x0, &y0)) continue;
                if (!d->project_world(snap.los_path[i + 1].x, snap.los_path[i + 1].y, snap.los_path[i + 1].z, &x1, &y1)) continue;

                if (snap.los.status == qol::LosStatus::TerrainClear) {
                    d->push_line(x0, y0, x1, y1, 2.0f, 0.30f, 0.92f, 0.50f, 0.85f);
                } else if (snap.los.status == qol::LosStatus::HullDown) {
                    d->push_line(x0, y0, x1, y1, 2.0f, 0.96f, 0.78f, 0.28f, 0.88f);
                } else {
                    if (seg_t <= block_f) {
                        d->push_line(x0, y0, x1, y1, 2.0f, 0.30f, 0.86f, 0.48f, 0.82f);
                    } else if ((i & 1u) == 0u) {
                        d->push_line(x0, y0, x1, y1, 1.6f, 0.92f, 0.34f, 0.28f, 0.72f);
                    }
                }
            }

            if (snap.los.has_crest) {
                float cx = 0.0f, cy = 0.0f;
                if (d->project_world(snap.los.crest_x, snap.los.crest_y + 0.8f, snap.los.crest_z, &cx, &cy) &&
                    in_safe_hud_rect(cx, cy, sw, sh)) {
                    if (snap.los.status == qol::LosStatus::HullDown) {
                        draw_diamond(d, cx, cy, 6.5f, 1.8f, 0.96f, 0.78f, 0.28f, 0.95f, true);
                        d->push_pill_tag(cx, cy - 16.0f, 0.92f, "CREST", 0.96f, 0.78f, 0.28f, 0.92f);
                    } else if (snap.los.status == qol::LosStatus::RidgeBlocked) {
                        draw_cross_x(d, cx, cy, 6.0f, 2.0f, 0.94f, 0.32f, 0.26f, 0.95f);
                        d->push_pill_tag(cx, cy - 16.0f, 0.92f, "BLOCKED", 0.94f, 0.32f, 0.26f, 0.92f);
                    }
                }
            }

            // Cursor tactical readout pill
            float tx = 0.0f, ty = 0.0f;
            if (d->project_world(snap.target_pos[0], snap.target_pos[1] + 0.6f, snap.target_pos[2], &tx, &ty)) {
                const char* st_str = "TERRAIN CLEAR";
                float ar = 0.30f, ag = 0.92f, ab = 0.50f;
                if (snap.los.status == qol::LosStatus::HullDown) {
                    st_str = snap.is_vehicle ? "HULL-DOWN" : "PARTIAL MASK";
                    ar = 0.96f; ag = 0.78f; ab = 0.28f;
                } else if (snap.los.status == qol::LosStatus::RidgeBlocked) {
                    st_str = "RIDGE BLOCKED";
                    ar = 0.94f; ag = 0.32f; ab = 0.26f;
                }
                char readout[96];
                snprintf(readout, sizeof(readout), "%dM | %+.0fM (%+.1f DEG) | %s",
                         static_cast<int>(snap.los.range_m + 0.5f),
                         snap.los.elev_delta_m,
                         snap.los.slope_deg,
                         st_str);
                float px = (std::max)(260.0f, (std::min)(sw - 200.0f, tx + 20.0f));
                float py = (std::max)(64.0f,  (std::min)(sh - 150.0f, ty - 26.0f));
                d->push_pill_tag(px, py, 1.05f, readout, ar, ag, ab, 0.95f);
            }
        }
    }

    // 4. Clickable Tactical QoL Toolbar & Bookmark Drawer (hidden when F6 Co-op menu is open)
    if (snap.show_toolbar && !snap.menu_open) {
        auto lay = qol::compute_toolbar_layout(sw, sh, snap.toolbar_collapsed, snap.panel_open);
        qol::UiButtonId hov = qol::hit_test_button(lay, snap.mouse_x, snap.mouse_y);

        if (lay.collapsed) {
            bool any_on = snap.cover_on || snap.range_on;
            draw_ui_btn(d, lay.btn_collapse, "QOL",
                        any_on, hov == qol::UiButtonId::Collapse,
                        snap.mouse_down && hov == qol::UiButtonId::Collapse, false,
                        0.94f, 0.76f, 0.28f);
            if (hov == qol::UiButtonId::Collapse) {
                d->push_pill_tag(lay.btn_collapse.x + lay.btn_collapse.w * 0.5f - 28.0f,
                                 lay.btn_collapse.y + lay.btn_collapse.h + 14.0f,
                                 0.92f, "EXPAND QOL BAR", 0.94f, 0.76f, 0.28f, 0.92f);
            }
        } else {
            int saved_count = 0;
            for (const auto& bm : snap.bookmarks) {
                if (bm.saved) ++saved_count;
            }
            char cams_lbl[24];
            if (saved_count > 0) snprintf(cams_lbl, sizeof(cams_lbl), "CAMS(%d)", saved_count);
            else                 snprintf(cams_lbl, sizeof(cams_lbl), "CAMS");

            draw_ui_btn(d, lay.btn_cover, "COVER",
                        snap.cover_on, hov == qol::UiButtonId::Cover,
                        snap.mouse_down && hov == qol::UiButtonId::Cover, false,
                        0.28f, 0.84f, 0.78f);
            draw_ui_btn(d, lay.btn_los, "LOS",
                        snap.range_on, hov == qol::UiButtonId::Los,
                        snap.mouse_down && hov == qol::UiButtonId::Los, false,
                        0.30f, 0.92f, 0.50f);
            draw_ui_btn(d, lay.btn_rings, "RINGS",
                        snap.rings_on && snap.range_on, hov == qol::UiButtonId::Rings,
                        snap.mouse_down && hov == qol::UiButtonId::Rings, false,
                        0.94f, 0.76f, 0.28f);
            draw_ui_btn(d, lay.btn_drawer, cams_lbl,
                        snap.panel_open, hov == qol::UiButtonId::Drawer,
                        snap.mouse_down && hov == qol::UiButtonId::Drawer, false,
                        0.42f, 0.78f, 0.96f);
            draw_ui_btn(d, lay.btn_collapse, "-",
                        false, hov == qol::UiButtonId::Collapse,
                        snap.mouse_down && hov == qol::UiButtonId::Collapse, false,
                        0.82f, 0.84f, 0.76f);

            // Hover tooltip when drawer is closed
            if (!lay.drawer_open && hov != qol::UiButtonId::None) {
                const char* tip = nullptr;
                float tip_cx = lay.toolbar_bounds.x + lay.toolbar_bounds.w * 0.5f;
                float tr = 0.94f, tg = 0.76f, tb = 0.28f;
                switch (hov) {
                    case qol::UiButtonId::Cover:
                        tip = "COVER INSPECTOR [ALT+C] | R-CLICK: NAT COVER";
                        tip_cx = lay.btn_cover.x + lay.btn_cover.w * 0.5f;
                        tr = 0.28f; tg = 0.84f; tb = 0.78f;
                        break;
                    case qol::UiButtonId::Los:
                        tip = "RANGEFINDER & HULL-DOWN LOS [ALT+R]";
                        tip_cx = lay.btn_los.x + lay.btn_los.w * 0.5f;
                        tr = 0.30f; tg = 0.92f; tb = 0.50f;
                        break;
                    case qol::UiButtonId::Rings:
                        tip = "TERRAIN RANGE RINGS [ALT+G]";
                        tip_cx = lay.btn_rings.x + lay.btn_rings.w * 0.5f;
                        break;
                    case qol::UiButtonId::Drawer:
                        tip = "CAMERA BOOKMARKS & OPTIONS [ALT+Q]";
                        tip_cx = lay.btn_drawer.x + lay.btn_drawer.w * 0.5f;
                        tr = 0.42f; tg = 0.78f; tb = 0.96f;
                        break;
                    case qol::UiButtonId::Collapse:
                        tip = "COLLAPSE TOOLBAR";
                        tip_cx = lay.btn_collapse.x - 24.0f;
                        break;
                    default: break;
                }
                if (tip) {
                    float clamped_x = (std::min)(sw - 180.0f, tip_cx);
                    d->push_pill_tag(clamped_x, lay.toolbar_bounds.y + lay.toolbar_bounds.h + 14.0f,
                                     0.92f, tip, tr, tg, tb, 0.95f);
                }
            }

            // Dropdown Drawer: Options + Clickable Camera Bookmarks
            if (lay.drawer_open) {
                const auto& db = lay.drawer_bounds;
                d->push_rect(db.x + 2.0f, db.y + 2.0f, db.w, db.h, 0.0f, 0.0f, 0.0f, 0.48f);
                d->push_rect(db.x, db.y, db.w, db.h, 0.05f, 0.07f, 0.06f, 0.93f);
                d->push_rect(db.x, db.y, db.w, 2.0f, 0.94f, 0.76f, 0.28f, 0.96f);
                d->push_border(db.x, db.y, db.w, db.h, 1.0f, 0.36f, 0.44f, 0.36f, 0.78f);

                draw_ui_btn(d, lay.btn_nat_cover, "NAT COVER",
                            snap.show_natural_cover, hov == qol::UiButtonId::NatCover,
                            snap.mouse_down && hov == qol::UiButtonId::NatCover, false,
                            0.72f, 0.76f, 0.52f);
                draw_ui_btn(d, lay.btn_cam_pins, "CAM PINS",
                            snap.show_world_markers, hov == qol::UiButtonId::CamPins,
                            snap.mouse_down && hov == qol::UiButtonId::CamPins, false,
                            0.42f, 0.78f, 0.96f);

                d->push_text(db.x + 10.0f, lay.btn_nat_cover.y + 30.0f, 0.95f,
                             snap.map_open ? "CAMERA BOOKMARKS (CLOSE 2D MAP)" : "CAMERA BOOKMARKS:",
                             0.90f, 0.90f, 0.84f, 0.92f);

                for (int i = 0; i < 4; ++i) {
                    bool is_saved = snap.bookmarks[i].saved;
                    char j_lbl[32];
                    if (is_saved) snprintf(j_lbl, sizeof(j_lbl), "CAM %d  [ALT+%d]", i + 1, i + 1);
                    else          snprintf(j_lbl, sizeof(j_lbl), "CAM %d  (EMPTY)", i + 1);

                    auto j_id = static_cast<qol::UiButtonId>(static_cast<uint8_t>(qol::UiButtonId::CamJump1) + i);
                    auto s_id = static_cast<qol::UiButtonId>(static_cast<uint8_t>(qol::UiButtonId::CamSet1) + i);

                    draw_ui_btn(d, lay.btn_cam_jump[i], j_lbl,
                                is_saved, hov == j_id, snap.mouse_down && hov == j_id, snap.map_open,
                                0.42f, 0.78f, 0.96f);
                    draw_ui_btn(d, lay.btn_cam_set[i], "SET",
                                false, hov == s_id, snap.mouse_down && hov == s_id, snap.map_open,
                                0.94f, 0.76f, 0.28f);
                }

                d->push_text(db.x + 10.0f, db.y + db.h - 32.0f, 0.88f,
                             "HOTKEYS: ALT+C/R/G | ALT+Q DRAWER", 0.68f, 0.74f, 0.68f, 0.86f);
                d->push_text(db.x + 10.0f, db.y + db.h - 18.0f, 0.88f,
                             "CAMS: CTRL+ALT+1..4 SAVE | ALT+1..4 JUMP", 0.68f, 0.74f, 0.68f, 0.86f);
            }
        }
    }

    // 5. Crisp Toast Banner (offset from Trench Digging's sh-196 to avoid overlap)
    if (snap.has_toast && !snap.toast_text.empty()) {
        float fade = (snap.toast_age_sec > 2.0f) ? (1.0f - (snap.toast_age_sec - 2.0f) / 0.8f) : 1.0f;
        if (fade > 0.02f) {
            float tr = snap.toast_is_warn ? 0.96f : 0.30f;
            float tg = snap.toast_is_warn ? 0.38f : 0.88f;
            float tb = snap.toast_is_warn ? 0.26f : 0.62f;
            d->push_pill_tag(sw * 0.5f, sh - 168.0f, 1.18f, snap.toast_text.c_str(), tr, tg, tb, fade * 0.96f);
        }
    }
}

float render_battle_tab(const GtmfOverlayDrawV1* d, float x, float y, float w, float alpha,
                        bool is_tacgame, bool /*battle_started*/) {
    if (!d || !is_tacgame) return 0.0f;
    d->push_text(x, y + 2.0f, 1.10f, "TACTICAL QOL OVERLAY (ALT+Q FOR LEGEND)", 0.94f, 0.76f, 0.28f, alpha);

    float bw = (w - 18.0f) * 0.25f;
    float by = y + 20.0f;
    float bh = 28.0f;

    if (d->ui_button(x, by, bw, bh, "COVER [ALT+C]", 1.00f,
                     0.28f, 0.84f, 0.78f, qol::is_cover_on(), false, alpha)) {
        qol::toggle_cover();
    }
    if (d->ui_button(x + bw + 6.0f, by, bw, bh, "NAT COVER", 1.00f,
                     0.72f, 0.76f, 0.52f, qol::is_natural_cover_on(), false, alpha)) {
        qol::toggle_natural_cover();
    }
    if (d->ui_button(x + (bw + 6.0f) * 2.0f, by, bw, bh, "LOS/RNG [ALT+R]", 1.00f,
                     0.30f, 0.92f, 0.50f, qol::is_rangefinder_on(), false, alpha)) {
        qol::toggle_rangefinder();
    }
    if (d->ui_button(x + (bw + 6.0f) * 3.0f, by, bw, bh, "RINGS [ALT+G]", 1.00f,
                     0.94f, 0.76f, 0.28f, qol::is_rings_on(), false, alpha)) {
        qol::toggle_rings();
    }
    return 58.0f;
}

} // namespace gtmf::qol_overlay
