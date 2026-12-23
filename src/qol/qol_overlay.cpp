#include "qol_overlay.h"
#include "qol_engine.h"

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

void draw_badge(const GtmfOverlayDrawV1* d, float x, float y, float w, float h,
                const char* label, bool on, float ar, float ag, float ab) {
    d->push_rect(x, y, w, h, 0.05f, 0.07f, 0.06f, 0.90f);
    d->push_border(x, y, w, h, 1.0f, on ? ar : 0.30f, on ? ag : 0.35f, on ? ab : 0.32f, on ? 0.85f : 0.55f);
    if (on) {
        d->push_rect(x, y, w, 2.0f, ar, ag, ab, 0.95f);
    }
    d->push_text_centered(x, y, w, h, 1.05f, label,
                          on ? 0.96f : 0.62f, on ? 0.97f : 0.65f, on ? 0.92f : 0.60f, 0.96f);
}

} // namespace

void render_world_overlay(const GtmfOverlayDrawV1* d, bool is_tacgame) {
    if (!d || !is_tacgame) return;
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

    // 4. Quick Settings & Hotkey Legend Panel (Alt+Q)
    if (snap.panel_open) {
        const float pw = 290.0f;
        const float ph = 186.0f;
        const float px = sw - pw - 66.0f;
        const float py = 64.0f;

        d->push_rect(px + 2.0f, py + 2.0f, pw, ph, 0.0f, 0.0f, 0.0f, 0.45f);
        d->push_rect(px, py, pw, ph, 0.05f, 0.07f, 0.06f, 0.92f);
        d->push_rect(px, py, pw, 2.0f, 0.94f, 0.76f, 0.28f, 0.95f);
        d->push_border(px, py, pw, ph, 1.0f, 0.36f, 0.44f, 0.36f, 0.75f);

        d->push_text(px + 10.0f, py + 9.0f, 1.15f, "TACTICAL QOL OVERLAY", 0.94f, 0.78f, 0.30f, 0.98f);
        d->push_text(px + pw - 52.0f, py + 10.0f, 0.95f, "[ALT+Q]", 0.65f, 0.70f, 0.65f, 0.85f);

        float bw = (pw - 26.0f) * 0.5f;
        draw_badge(d, px + 10.0f, py + 32.0f, bw, 22.0f, "COVER [ALT+C]", snap.cover_on, 0.28f, 0.84f, 0.78f);
        draw_badge(d, px + 16.0f + bw, py + 32.0f, bw, 22.0f, "LOS/RNG [ALT+R]", snap.range_on, 0.30f, 0.92f, 0.50f);
        draw_badge(d, px + 10.0f, py + 58.0f, bw, 22.0f, "RINGS [ALT+G]", snap.rings_on, 0.94f, 0.76f, 0.28f);
        draw_badge(d, px + 16.0f + bw, py + 58.0f, bw, 22.0f, "NAT COVER", snap.show_natural_cover, 0.72f, 0.76f, 0.52f);

        d->push_text(px + 10.0f, py + 90.0f, 1.00f, "CAMERA BOOKMARKS:", 0.86f, 0.88f, 0.82f, 0.92f);
        float slot_w = (pw - 32.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            char sl[16];
            snprintf(sl, sizeof(sl), "CAM %d", i + 1);
            draw_badge(d, px + 10.0f + i * (slot_w + 4.0f), py + 106.0f, slot_w, 20.0f,
                       sl, snap.bookmarks[i].saved, 0.42f, 0.78f, 0.96f);
        }
        d->push_text(px + 10.0f, py + 136.0f, 0.95f, "SAVE: CTRL+ALT+1..4", 0.74f, 0.78f, 0.72f, 0.88f);
        d->push_text(px + 10.0f, py + 150.0f, 0.95f, "JUMP: ALT+1..4", 0.74f, 0.78f, 0.72f, 0.88f);
        d->push_text(px + 10.0f, py + 164.0f, 0.95f, "TRENCHES: ALT+D (IF INSTALLED)", 0.62f, 0.68f, 0.62f, 0.80f);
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
