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
                 float ar, float ag, float ab, float ui_scale = 1.0f) {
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
    d->push_text_centered(r.x, r.y, r.w, r.h, 1.00f * ui_scale, label, tr, tg, tb, disabled ? 0.60f : 0.96f);
}

void render_binocular_reticle(const GtmfOverlayDrawV1* d, float sw, float sh, int style,
                              float azimuth_deg, float mil_px_in, bool night_glow,
                              bool has_range, float range_m, bool auto_mode) {
    const float cx = sw * 0.5f;
    const float cy = sh * 0.5f;
    const float mil_px = (mil_px_in > 1.0f) ? mil_px_in : (std::max)(4.5f, sh * 0.0082f);
    const float col_r = night_glow ? 0.98f : 0.08f;
    const float col_g = night_glow ? 0.56f : 0.10f;
    const float col_b = night_glow ? 0.16f : 0.08f;
    const float col_a = night_glow ? 0.90f : 0.88f;
    const float hi_r  = night_glow ? 0.10f : 0.88f;
    const float hi_g  = night_glow ? 0.06f : 0.92f;
    const float hi_b  = night_glow ? 0.02f : 0.78f;
    const float hi_a  = night_glow ? 0.55f : 0.30f;
    const float txt_r = night_glow ? 0.98f : 0.10f;
    const float txt_g = night_glow ? 0.58f : 0.12f;
    const float txt_b = night_glow ? 0.18f : 0.10f;

    auto draw_etched_line = [&](float x0, float y0, float x1, float y1, float t) {
        d->push_line(x0 + 0.8f, y0 + 0.8f, x1 + 0.8f, y1 + 0.8f, t, hi_r, hi_g, hi_b, hi_a);
        d->push_line(x0, y0, x1, y1, t, col_r, col_g, col_b, col_a);
    };

    // Subtle circular optical lens aperture vignette framing the corners
    const float vig_r     = (std::min)(sw, sh) * 0.46f;
    const float outer_r   = sqrtf(cx * cx + cy * cy) + 32.0f;
    const int   vig_segs  = 24;
    for (int i = 0; i < vig_segs; ++i) {
        float a0 = (static_cast<float>(i) / vig_segs) * 6.2831853f;
        float a1 = (static_cast<float>(i + 1) / vig_segs) * 6.2831853f;
        float ix0 = cx + cosf(a0) * vig_r,   iy0 = cy + sinf(a0) * vig_r;
        float ix1 = cx + cosf(a1) * vig_r,   iy1 = cy + sinf(a1) * vig_r;
        float ox0 = cx + cosf(a0) * outer_r, oy0 = cy + sinf(a0) * outer_r;
        float ox1 = cx + cosf(a1) * outer_r, oy1 = cy + sinf(a1) * outer_r;
        d->push_tri(ix0, iy0, ox0, oy0, ox1, oy1, 0.02f, 0.03f, 0.02f, 0.58f);
        d->push_tri(ix0, iy0, ox1, oy1, ix1, iy1, 0.02f, 0.03f, 0.02f, 0.58f);
    }
    d->push_ring(cx, cy, vig_r, 2.0f, 48, 0.03f, 0.04f, 0.03f, 0.72f);

    const char* style_name = "DIENSTGLAS 6x30";
    if (style == 2) {
        // German Zeiss TZF 9b / 12 tank gunner sight: 7-triangle stadiametric rangefinder + range arc
        style_name = "TZF 9b / 12";
        const float tri_base_y = cy;
        const float main_h     = mil_px * 3.8f;
        const float main_w     = mil_px * 2.1f;
        const float side_h     = mil_px * 1.9f;
        const float side_w     = mil_px * 1.05f;
        // Central aiming triangle (apex right at screen center)
        draw_etched_line(cx - main_w, tri_base_y + main_h, cx, tri_base_y, 1.8f);
        draw_etched_line(cx + main_w, tri_base_y + main_h, cx, tri_base_y, 1.8f);
        draw_etched_line(cx - main_w, tri_base_y + main_h, cx + main_w, tri_base_y + main_h, 1.5f);
        // 3 flanking triangles each side at 4-mil Strich intervals
        for (int s = -3; s <= 3; ++s) {
            if (s == 0) continue;
            float tx = cx + static_cast<float>(s) * (4.0f * mil_px);
            draw_etched_line(tx - side_w, tri_base_y + side_h, tx, tri_base_y, 1.3f);
            draw_etched_line(tx + side_w, tri_base_y + side_h, tx, tri_base_y, 1.3f);
            draw_etched_line(tx - side_w, tri_base_y + side_h, tx + side_w, tri_base_y + side_h, 1.1f);
        }
        // Outer horizontal baseline ticks (-32..+32 mils)
        draw_etched_line(cx - 34.0f * mil_px, cy, cx - 14.0f * mil_px, cy, 1.4f);
        draw_etched_line(cx + 14.0f * mil_px, cy, cx + 34.0f * mil_px, cy, 1.4f);
        for (int m = -30; m <= 30; m += 4) {
            if (m >= -12 && m <= 12) continue;
            float px = cx + static_cast<float>(m) * mil_px;
            float th = (abs(m) % 8 == 0) ? 7.0f : 4.0f;
            draw_etched_line(px, cy - th, px, cy + th, 1.1f);
        }
        // Outer subtle circular sight vignette ring + top range drum ticks
        const float ring_r = (std::min)(sw, sh) * 0.40f;
        const int segs = 48;
        for (int i = 0; i < segs; ++i) {
            float a0 = (static_cast<float>(i) / segs) * 6.2831853f;
            float a1 = (static_cast<float>(i + 1) / segs) * 6.2831853f;
            draw_etched_line(cx + cosf(a0) * ring_r, cy + sinf(a0) * ring_r,
                             cx + cosf(a1) * ring_r, cy + sinf(a1) * ring_r, 1.2f);
        }
        // Range drum scale along upper-left arc (PzGr 39 / 400..1600m)
        const char* dlbls[5] = {"4", "8", "12", "16", "20"};
        for (int i = 0; i < 5; ++i) {
            float ang = -2.35f + static_cast<float>(i) * 0.34f;
            float r0 = ring_r - 12.0f, r1 = ring_r - 2.0f;
            draw_etched_line(cx + cosf(ang) * r0, cy + sinf(ang) * r0,
                             cx + cosf(ang) * r1, cy + sinf(ang) * r1, 1.4f);
            d->push_text(cx + cosf(ang) * (r0 - 16.0f) - 6.0f,
                         cy + sinf(ang) * (r0 - 16.0f) - 4.0f,
                         0.85f, dlbls[i], txt_r, txt_g, txt_b, 0.85f);
        }
    } else if (style == 3) {
        // Soviet TMFD-7 / PT-4-7 tank gunner sight: sharp cross + AP/HE ballistic ladder + 2.7m stadia
        style_name = "TMFD-7 / PT-4-7";
        draw_etched_line(cx - 38.0f * mil_px, cy, cx - 3.0f * mil_px, cy, 1.5f);
        draw_etched_line(cx + 3.0f * mil_px, cy, cx + 38.0f * mil_px, cy, 1.5f);
        draw_etched_line(cx, cy - 22.0f * mil_px, cx, cy - 3.0f * mil_px, 1.5f);
        draw_etched_line(cx, cy + 3.0f * mil_px, cx, cy + 30.0f * mil_px, 1.5f);
        // Horizontal deflection ticks (-30..+30 mils)
        for (int m = -30; m <= 30; m += 5) {
            if (m == 0) continue;
            float px = cx + static_cast<float>(m) * mil_px;
            float th = (m % 10 == 0) ? 9.0f : 5.0f;
            draw_etched_line(px, cy - th, px, cy + th, 1.2f);
            if (m % 10 == 0) {
                char num[8];
                snprintf(num, sizeof(num), "%d", abs(m));
                d->push_text(px - 6.0f, cy - th - 12.0f, 0.85f, num, txt_r, txt_g, txt_b, 0.82f);
            }
        }
        // Central AP / HE ballistic drop ladder (400 / 800 / 1200 / 1600 / 2000m)
        const char* blbls[5] = {"4", "8", "12", "16", "20"};
        for (int i = 0; i < 5; ++i) {
            float dy = cy + (static_cast<float>(i + 1) * 5.2f) * mil_px;
            float tw = (i % 2 == 0) ? 14.0f : 9.0f;
            draw_etched_line(cx - tw, dy, cx + tw, dy, 1.2f);
            d->push_text(cx + tw + 4.0f, dy - 4.0f, 0.82f, blbls[i], txt_r, txt_g, txt_b, 0.82f);
        }
        // Central aiming point (small hollow chevron)
        draw_etched_line(cx - 4.5f, cy + 5.0f, cx, cy, 1.4f);
        draw_etched_line(cx + 4.5f, cy + 5.0f, cx, cy, 1.4f);
    } else if (style == 1) {
        // Style 1 = Soviet B6x30 binoculars (distinct tysyachnye mil-grid: 0-5-10-20-30-40 H, vertical drop scale)
        style_name = "B6x30";
        draw_etched_line(cx - 42.0f * mil_px, cy, cx - 2.5f * mil_px, cy, 1.5f);
        draw_etched_line(cx + 2.5f * mil_px, cy, cx + 42.0f * mil_px, cy, 1.5f);
        for (int m = -40; m <= 40; m += 5) {
            if (m == 0) continue;
            float px = cx + static_cast<float>(m) * mil_px;
            float th = (m % 10 == 0) ? 12.0f : 6.0f;
            draw_etched_line(px, cy - th * 0.4f, px, cy + th, (m % 10 == 0) ? 1.6f : 1.1f);
            if (m % 10 == 0) {
                char num[8];
                snprintf(num, sizeof(num), "%d", abs(m) / 10);
                d->push_text(px - 3.5f, cy + th + 4.0f, 0.88f, num, txt_r, txt_g, txt_b, 0.84f);
            }
        }
        // Asymmetric Soviet vertical scale (taller downward drop ladder for artillery correction)
        draw_etched_line(cx, cy - 18.0f * mil_px, cx, cy - 2.5f * mil_px, 1.4f);
        draw_etched_line(cx, cy + 2.5f * mil_px, cx, cy + 32.0f * mil_px, 1.4f);
        for (int m = -15; m <= 30; m += 5) {
            if (m == 0) continue;
            float py = cy + static_cast<float>(m) * mil_px;
            float tw = (m % 10 == 0) ? 11.0f : 5.5f;
            draw_etched_line(cx - tw, py, cx + tw, py, (m % 10 == 0) ? 1.5f : 1.1f);
            if (m > 0 && m % 10 == 0) {
                char num[8];
                snprintf(num, sizeof(num), "%d", m / 10);
                d->push_text(cx + tw + 4.0f, py - 4.0f, 0.84f, num, txt_r, txt_g, txt_b, 0.84f);
            }
        }
        // Tiny center dot cross
        draw_etched_line(cx - 2.0f, cy, cx + 2.0f, cy, 1.4f);
        draw_etched_line(cx, cy - 2.0f, cx, cy + 2.0f, 1.4f);
    } else {
        // Style 0 = German Dienstglas 6x30 Strichplatte + 2.7m stadiametric rangefinder
        style_name = "DIENSTGLAS 6x30";
        for (int m = -40; m <= 40; m += 5) {
            if (m >= -5 && m <= 5) continue;
            float px = cx + static_cast<float>(m) * mil_px;
            float th = (m % 10 == 0) ? 10.0f : 5.5f;
            draw_etched_line(px, cy - th, px, cy + th, (m % 10 == 0) ? 1.6f : 1.1f);
            if (m % 10 == 0) {
                char num[8];
                snprintf(num, sizeof(num), "%d", abs(m));
                d->push_text(px - 5.0f, cy + th + 4.0f, 0.85f, num, txt_r, txt_g, txt_b, 0.80f);
            }
        }
        draw_etched_line(cx - 42.0f * mil_px, cy, cx - 5.0f * mil_px, cy, 1.3f);
        draw_etched_line(cx + 5.0f * mil_px, cy, cx + 42.0f * mil_px, cy, 1.3f);

        for (int m = -25; m <= 25; m += 5) {
            if (m >= -5 && m <= 5) continue;
            float py = cy + static_cast<float>(m) * mil_px;
            float tw = (m % 10 == 0) ? 9.0f : 5.0f;
            draw_etched_line(cx - tw, py, cx + tw, py, (m % 10 == 0) ? 1.5f : 1.1f);
        }
        draw_etched_line(cx, cy - 27.0f * mil_px, cx, cy - 5.0f * mil_px, 1.3f);
        draw_etched_line(cx, cy + 5.0f * mil_px, cx, cy + 27.0f * mil_px, 1.3f);

        draw_etched_line(cx - 4.0f, cy, cx - 1.5f, cy, 1.2f);
        draw_etched_line(cx + 1.5f, cy, cx + 4.0f, cy, 1.2f);
        draw_etched_line(cx, cy - 4.0f, cx, cy - 1.5f, 1.2f);
        draw_etched_line(cx, cy + 1.5f, cx, cy + 4.0f, 1.2f);

        // Stadiametric 2.7m tank-height rangefinder curve (bottom-right quadrant)
        const float sx0 = cx + 18.0f * mil_px;
        const float sy0 = cy + 22.0f * mil_px;
        const float ranges_m[4] = {400.0f, 600.0f, 1000.0f, 1500.0f};
        const char* rlbls[4]    = {"4", "6", "10", "15"};
        const float step_w = 18.0f;
        draw_etched_line(sx0, sy0, sx0 + step_w * 3.4f, sy0, 1.3f);
        for (int i = 0; i < 4; ++i) {
            float x = sx0 + static_cast<float>(i) * step_w;
            float h_mils = (2.7f / ranges_m[i]) * 1000.0f;
            float h_px   = h_mils * mil_px;
            draw_etched_line(x, sy0, x, sy0 - h_px, 1.3f);
            d->push_text(x - 3.0f, sy0 + 4.0f, 0.85f, rlbls[i], txt_r, txt_g, txt_b, 0.82f);
            if (i + 1 < 4) {
                float nx = sx0 + static_cast<float>(i + 1) * step_w;
                float nh = (2.7f / ranges_m[i + 1]) * 1000.0f * mil_px;
                draw_etched_line(x, sy0 - h_px, nx, sy0 - nh, 1.3f);
            }
        }
    }

    // Top-center live compass azimuth + center range pill
    char range_buf[24] = {};
    if (has_range) snprintf(range_buf, sizeof(range_buf), " | %dM", static_cast<int>(range_m + 0.5f));
    char az_txt[88];
    snprintf(az_txt, sizeof(az_txt), "%s %03d DEG%s | %s%s%s",
             qol::azimuth_cardinal(azimuth_deg),
             static_cast<int>(azimuth_deg + 0.5f) % 360,
             range_buf,
             style_name,
             auto_mode ? " (AUTO)" : "",
             night_glow ? " [NIGHT]" : "");
    d->push_pill_tag(cx, 54.0f, 1.00f, az_txt,
                     night_glow ? 0.98f : 0.94f,
                     night_glow ? 0.56f : 0.76f,
                     night_glow ? 0.16f : 0.28f, 0.92f);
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

    // 1.5 Command-Link Visualizer (HQ-to-squad comms lines)
    if (!snap.map_open && snap.comms_on) {
        for (const auto& edge : snap.comm_links) {
            float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
            if (!d->project_world(edge.sx, edge.sy + 1.6f, edge.sz, &x0, &y0)) continue;
            if (!d->project_world(edge.px, edge.py + 1.6f, edge.pz, &x1, &y1)) continue;
            if (!in_safe_hud_rect(x0, y0, sw, sh) && !in_safe_hud_rect(x1, y1, sw, sh)) continue;

            if (edge.in_comms) {
                d->push_line(x0, y0, x1, y1, 1.5f, 0.26f, 0.86f, 0.58f, 0.65f);
            } else {
                // Dashed amber/red severed link
                constexpr int kSegs = 8;
                for (int s = 0; s < kSegs; s += 2) {
                    float t0 = static_cast<float>(s) / static_cast<float>(kSegs);
                    float t1 = static_cast<float>(s + 1) / static_cast<float>(kSegs);
                    d->push_line(x0 + (x1 - x0) * t0, y0 + (y1 - y0) * t0,
                                 x0 + (x1 - x0) * t1, y0 + (y1 - y0) * t1,
                                 1.6f, 0.94f, 0.40f, 0.28f, 0.78f);
                }
                if (in_safe_hud_rect(x0, y0, sw, sh)) {
                    d->push_pill_tag(x0, y0 - 14.0f, 0.85f, "NO COMMS", 0.94f, 0.40f, 0.28f, 0.88f);
                }
            }
        }
        for (const auto& hq : snap.hq_positions) {
            float hx = 0.0f, hy = 0.0f;
            if (!d->project_world(hq.x, hq.y + 2.5f, hq.z, &hx, &hy)) continue;
            if (!in_safe_hud_rect(hx, hy, sw, sh)) continue;
            draw_diamond(d, hx, hy, 6.0f, 1.6f, 0.42f, 0.86f, 0.96f, 0.92f, true);
            d->push_pill_tag(hx, hy - 14.0f, 0.88f, "HQ", 0.42f, 0.86f, 0.96f, 0.90f);
        }
    }

    // 2. Cover & Entrenchment Inspector
    if (!snap.map_open && snap.cover_on && snap.has_cover_anchor) {
        for (const auto& c : snap.cover_slots) {
            float sx = 0.0f, sy = 0.0f;
            if (!d->project_world(c.x, c.y + 0.45f, c.z, &sx, &sy)) continue;
            if (!in_safe_hud_rect(sx, sy, sw, sh)) continue;

            float a = c.fade;
            float cr = 0.72f, cg = 0.76f, cb = 0.52f;
            switch (c.tier) {
                case qol::CoverTier::Fortification:
                    cr = 0.22f; cg = 0.90f; cb = 0.48f;
                    draw_diamond(d, sx, sy, 6.0f, 1.6f, cr, cg, cb, 0.92f * a, true);
                    break;
                case qol::CoverTier::DugTrench:
                    cr = 0.28f; cg = 0.84f; cb = 0.78f;
                    draw_diamond(d, sx, sy, 5.2f, 1.5f, cr, cg, cb, 0.88f * a, false);
                    break;
                case qol::CoverTier::Building:
                    cr = 0.42f; cg = 0.72f; cb = 0.96f;
                    d->push_border(sx - 4.5f, sy - 4.5f, 9.0f, 9.0f, 1.4f, cr, cg, cb, 0.88f * a);
                    break;
                case qol::CoverTier::Crater:
                    cr = 0.94f; cg = 0.72f; cb = 0.28f;
                    d->push_ring(sx, sy, 4.8f, 1.4f, 12, cr, cg, cb, 0.86f * a);
                    break;
                case qol::CoverTier::Natural:
                default:
                    d->push_rect(sx - 2.0f, sy - 2.0f, 4.0f, 4.0f, cr, cg, cb, 0.62f * a);
                    break;
            }

            // Directional firing arc arrow for directional cover slots
            if (c.has_dir && !c.is_omni &&
                (c.tier != qol::CoverTier::Natural || c.dist_m < 55.0f)) {
                float tx = 0.0f, ty = 0.0f;
                if (d->project_world(c.x + c.dir_x * 2.2f, c.y + 0.45f, c.z + c.dir_z * 2.2f, &tx, &ty)) {
                    float dx = tx - sx, dy = ty - sy;
                    float len = sqrtf(dx * dx + dy * dy);
                    if (len > 3.0f && len < 80.0f) {
                        float ux = dx / len, uy = dy / len;
                        float px = -uy, py = ux;
                        float tip_x = sx + ux * (std::min)(len, 16.0f);
                        float tip_y = sy + uy * (std::min)(len, 16.0f);
                        d->push_line(sx, sy, tip_x, tip_y, 1.4f, cr, cg, cb, 0.82f * a);
                        d->push_line(tip_x, tip_y, tip_x - ux * 4.5f + px * 3.0f, tip_y - uy * 4.5f + py * 3.0f,
                                     1.3f, cr, cg, cb, 0.82f * a);
                        d->push_line(tip_x, tip_y, tip_x - ux * 4.5f - px * 3.0f, tip_y - uy * 4.5f - py * 3.0f,
                                     1.3f, cr, cg, cb, 0.82f * a);
                    }
                }
            }
        }

        if (snap.has_hovered_cover) {
            const auto& hc = snap.hovered_cover;
            float hx = 0.0f, hy = 0.0f;
            if (d->project_world(hc.x, hc.y + 0.8f, hc.z, &hx, &hy) && in_safe_hud_rect(hx, hy, sw, sh)) {
                char cinfo[64];
                if (!hc.is_omni && hc.has_dir) {
                    float deg = qol::compute_azimuth_deg(hc.dir_x, hc.dir_z);
                    snprintf(cinfo, sizeof(cinfo), "%s | FACES %s",
                             qol::cover_tier_name(hc.tier), qol::azimuth_cardinal(deg));
                } else {
                    snprintf(cinfo, sizeof(cinfo), "%s | %s",
                             qol::cover_tier_name(hc.tier), hc.is_omni ? "360 OMNI" : "COVER");
                }
                d->push_pill_tag(hx, (std::max)(74.0f, hy - 18.0f), 0.90f, cinfo, 0.28f, 0.84f, 0.78f, 0.92f);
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

        // 3a-bis. Frontal +-30 deg armor / gun-traverse wedge for selected vehicles & AT guns
        if (snap.is_vehicle && snap.has_unit_dir && snap.front_wedge_pts.size() >= 2) {
            float ux = 0.0f, uy = 0.0f;
            bool has_u = d->project_world(snap.unit_pos[0], snap.unit_pos[1] + 0.35f, snap.unit_pos[2], &ux, &uy);
            const auto& fpts = snap.front_wedge_pts;
            for (size_t i = 0; i + 1 < fpts.size(); ++i) {
                float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
                if (d->project_world(fpts[i].x, fpts[i].y, fpts[i].z, &x0, &y0) &&
                    d->project_world(fpts[i + 1].x, fpts[i + 1].y, fpts[i + 1].z, &x1, &y1)) {
                    if (in_safe_hud_rect(x0, y0, sw, sh) || in_safe_hud_rect(x1, y1, sw, sh)) {
                        d->push_line(x0, y0, x1, y1, 1.6f, 0.86f, 0.78f, 0.32f, 0.65f);
                    }
                }
            }
            if (has_u && in_safe_hud_rect(ux, uy, sw, sh)) {
                for (size_t end_i : {size_t(0), fpts.size() - 1}) {
                    float ex = 0.0f, ey = 0.0f;
                    if (d->project_world(fpts[end_i].x, fpts[end_i].y, fpts[end_i].z, &ex, &ey)) {
                        d->push_line(ux, uy, ex, ey, 1.4f, 0.86f, 0.78f, 0.32f, 0.55f);
                    }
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
                    } else if (snap.los.status == qol::LosStatus::BuildingBlocked) {
                        draw_cross_x(d, cx, cy, 6.0f, 2.0f, 0.94f, 0.52f, 0.24f, 0.95f);
                        d->push_pill_tag(cx, cy - 16.0f, 0.92f, "BLDG", 0.94f, 0.52f, 0.24f, 0.92f);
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
                } else if (snap.los.status == qol::LosStatus::BuildingBlocked) {
                    st_str = "BLDG OBSTRUCTED";
                    ar = 0.94f; ag = 0.52f; ab = 0.24f;
                } else if (snap.los.status == qol::LosStatus::RidgeBlocked) {
                    st_str = "RIDGE BLOCKED";
                    ar = 0.94f; ag = 0.32f; ab = 0.26f;
                }
                char readout[128];
                if (snap.is_vehicle && snap.has_unit_dir) {
                    float aspect_deg = qol::compute_aspect_angle_deg(
                        snap.unit_dir[0], snap.unit_dir[2],
                        snap.target_pos[0] - snap.unit_pos[0],
                        snap.target_pos[2] - snap.unit_pos[2]);
                    const char* aspect_lbl = qol::classify_armor_aspect(aspect_deg);
                    snprintf(readout, sizeof(readout), "%dM | %+.0fM (%+.1f DEG) | %s | %.0f DEG %s",
                             static_cast<int>(snap.los.range_m + 0.5f),
                             snap.los.elev_delta_m,
                             snap.los.slope_deg,
                             st_str,
                             aspect_deg,
                             aspect_lbl);
                } else {
                    snprintf(readout, sizeof(readout), "%dM | %+.0fM (%+.1f DEG) | %s",
                             static_cast<int>(snap.los.range_m + 0.5f),
                             snap.los.elev_delta_m,
                             snap.los.slope_deg,
                             st_str);
                }
                float px = (std::max)(260.0f, (std::min)(sw - 200.0f, tx + 20.0f));
                float py = (std::max)(64.0f,  (std::min)(sh - 150.0f, ty - 26.0f));
                d->push_pill_tag(px, py, 1.05f, readout, ar, ag, ab, 0.95f);
            }

            // Compact Terrain Elevation Cross-Section Mini-Profile (bottom-center)
            if (snap.show_elev_profile && snap.los_ground_ys.size() >= 2) {
                auto prof = qol::build_los_elevation_profile(
                    snap.los_ground_ys,
                    snap.unit_pos[1] + snap.los_eye_h_m,
                    snap.target_pos[1] + snap.los_target_h_m);
                if (prof.norm_terrain.size() >= 2) {
                    const float pw = 228.0f, ph = 54.0f;
                    const float px0 = sw * 0.5f - pw * 0.5f;
                    const float py0 = sh - 146.0f;

                    float sr = 0.30f, sg = 0.92f, sb = 0.50f;
                    const char* short_st = "CLEAR";
                    if (snap.los.status == qol::LosStatus::HullDown) {
                        sr = 0.96f; sg = 0.78f; sb = 0.28f;
                        short_st = snap.is_vehicle ? "HULL-DN" : "MASKED";
                    } else if (snap.los.status == qol::LosStatus::BuildingBlocked) {
                        sr = 0.94f; sg = 0.52f; sb = 0.24f;
                        short_st = "BLDG";
                    } else if (snap.los.status == qol::LosStatus::RidgeBlocked) {
                        sr = 0.94f; sg = 0.32f; sb = 0.26f;
                        short_st = "BLOCKED";
                    }

                    d->push_rect(px0 + 1.5f, py0 + 1.5f, pw, ph, 0.0f, 0.0f, 0.0f, 0.48f);
                    d->push_rect(px0, py0, pw, ph, 0.05f, 0.07f, 0.06f, 0.88f);
                    d->push_rect(px0, py0, pw, 2.0f, sr, sg, sb, 0.95f);
                    d->push_border(px0, py0, pw, ph, 1.0f, 0.32f, 0.40f, 0.32f, 0.75f);

                    d->push_text(px0 + 7.0f, py0 + 4.0f, 0.80f, "LOS PROFILE", 0.82f, 0.86f, 0.78f, 0.92f);
                    char pinfo[48];
                    snprintf(pinfo, sizeof(pinfo), "%+.0fM %s", snap.los.elev_delta_m, short_st);
                    d->push_text(px0 + pw - 86.0f, py0 + 4.0f, 0.80f, pinfo, sr, sg, sb, 0.95f);

                    const float gx = px0 + 8.0f;
                    const float gy = py0 + 18.0f;
                    const float gw = pw - 16.0f;
                    const float gh = ph - 24.0f;
                    const float base_y = gy + gh;
                    const size_t np = prof.norm_terrain.size();

                    for (size_t i = 0; i + 1 < np; ++i) {
                        float t0 = static_cast<float>(i) / static_cast<float>(np - 1);
                        float t1 = static_cast<float>(i + 1) / static_cast<float>(np - 1);
                        float sx0 = gx + gw * t0;
                        float sx1 = gx + gw * t1;
                        float sy0 = base_y - prof.norm_terrain[i] * gh;
                        float sy1 = base_y - prof.norm_terrain[i + 1] * gh;
                        float fill_top = 0.5f * (sy0 + sy1);
                        float fill_h = (std::max)(1.0f, base_y - fill_top);
                        d->push_rect(sx0, fill_top, (std::max)(1.5f, sx1 - sx0 + 0.5f), fill_h, 0.22f, 0.30f, 0.22f, 0.65f);
                        d->push_line(sx0, sy0, sx1, sy1, 1.3f, 0.60f, 0.76f, 0.58f, 0.92f);
                    }

                    float lsy = base_y - prof.norm_start_y * gh;
                    float ley = base_y - prof.norm_end_y * gh;
                    if (snap.los.status == qol::LosStatus::RidgeBlocked || snap.los.status == qol::LosStatus::BuildingBlocked) {
                        float bf = (std::max)(0.05f, (std::min)(0.95f, snap.los.block_frac));
                        float bmx = gx + gw * bf;
                        float bmy = lsy + (ley - lsy) * bf;
                        d->push_line(gx, lsy, bmx, bmy, 1.5f, 0.30f, 0.88f, 0.48f, 0.90f);
                        d->push_line(bmx, bmy, gx + gw, ley, 1.2f, 0.94f, 0.32f, 0.26f, 0.78f);
                    } else {
                        d->push_line(gx, lsy, gx + gw, ley, 1.5f, sr, sg, sb, 0.92f);
                    }
                    if (snap.los.has_crest) {
                        float bf = (std::max)(0.02f, (std::min)(0.98f, snap.los.block_frac));
                        float cx_tick = gx + gw * bf;
                        d->push_rect(cx_tick - 1.0f, gy, 2.0f, gh, sr, sg, sb, 0.88f);
                    }
                }
            }
        }
    }

    // 4. Clickable Tactical QoL Toolbar, Bookmark Drawer & Battle Feed (hidden when F6 Co-op menu is open)
    if (snap.show_toolbar && !snap.menu_open) {
        const int feed_n = snap.feed_on ? static_cast<int>(snap.feed_events.size()) : 0;
        auto lay = qol::compute_toolbar_layout(sw, sh, snap.toolbar_collapsed, snap.panel_open, feed_n,
                                               snap.toolbar_x_permil, snap.toolbar_y_permil);
        const float uis = lay.ui_scale;
        qol::UiButtonId hov = qol::hit_test_button(lay, snap.mouse_x, snap.mouse_y);

        // 4a. Clickable Battle Event Feed (top-left safe zone, with arrival flash & countdown bar)
        const uint64_t now_tick = GetTickCount64();
        const float    dur_ms   = (std::max)(1000.0f, snap.feed_dur_sec * 1000.0f);
        for (int i = 0; i < lay.feed_row_count; ++i) {
            const auto& ev = snap.feed_events[static_cast<size_t>(i)];
            const auto& fr = lay.btn_feed[i];
            float ar = 0.42f, ag = 0.78f, ab = 0.96f;
            if (ev.sev == qol::FeedSeverity::Critical)     { ar = 0.96f; ag = 0.30f; ab = 0.24f; }
            else if (ev.sev == qol::FeedSeverity::Warn)    { ar = 0.96f; ag = 0.74f; ab = 0.24f; }
            else if (ev.sev == qol::FeedSeverity::Contact) { ar = 0.94f; ag = 0.48f; ab = 0.24f; }

            float age_ms = (now_tick >= ev.created_ms) ? static_cast<float>(now_tick - ev.created_ms) : 0.0f;
            float rem_frac = (std::max)(0.0f, (std::min)(1.0f, 1.0f - age_ms / dur_ms));
            float flash = (age_ms < 900.0f) ? (1.0f - age_ms / 900.0f) : 0.0f;

            auto fid = static_cast<qol::UiButtonId>(static_cast<uint8_t>(qol::UiButtonId::FeedRow0) + i);
            bool is_hov = (hov == fid);
            d->push_rect(fr.x + 1.5f, fr.y + 1.5f, fr.w, fr.h, 0.0f, 0.0f, 0.0f, 0.45f);
            d->push_rect(fr.x, fr.y, fr.w, fr.h,
                         (is_hov ? 0.14f : 0.06f) + flash * 0.12f * ar,
                         (is_hov ? 0.17f : 0.08f) + flash * 0.12f * ag,
                         (is_hov ? 0.15f : 0.07f) + flash * 0.12f * ab, 0.88f);
            d->push_rect(fr.x, fr.y, 3.0f, fr.h, ar, ag, ab, 0.96f);
            d->push_rect(fr.x, fr.y + fr.h - 2.0f, fr.w * rem_frac, 2.0f, ar, ag, ab, 0.72f);
            d->push_border(fr.x, fr.y, fr.w, fr.h, is_hov ? 1.4f : 1.0f, ar, ag, ab, is_hov ? 0.92f : 0.55f);
            d->push_text(fr.x + 8.0f * uis, fr.y + 7.0f * uis, 0.95f * uis, ev.text.c_str(), 0.96f, 0.97f, 0.92f, 0.95f);
            d->push_text(fr.x + fr.w - 34.0f * uis, fr.y + 7.0f * uis, 0.85f * uis, "JUMP", ar, ag, ab, is_hov ? 1.0f : 0.78f);
        }

        // 4b. Diegetic Commander View Tether Indicator & Ground Boundary Ring
        if (snap.cmd_view_on && !snap.map_open) {
            if (snap.cmd_tether_ring.size() >= 2) {
                float tr = snap.cmd_tether_clamped ? 0.96f : 0.42f;
                float tg = snap.cmd_tether_clamped ? 0.68f : 0.84f;
                float tb = snap.cmd_tether_clamped ? 0.24f : 0.52f;
                float ta = snap.cmd_tether_clamped ? 0.72f : 0.44f;
                for (size_t s = 0; s + 1 < snap.cmd_tether_ring.size(); s += 2) {
                    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
                    if (!d->project_world(snap.cmd_tether_ring[s].x, snap.cmd_tether_ring[s].y, snap.cmd_tether_ring[s].z, &x0, &y0)) continue;
                    if (!d->project_world(snap.cmd_tether_ring[s + 1].x, snap.cmd_tether_ring[s + 1].y, snap.cmd_tether_ring[s + 1].z, &x1, &y1)) continue;
                    if (!in_safe_hud_rect(x0, y0, sw, sh) && !in_safe_hud_rect(x1, y1, sw, sh)) continue;
                    d->push_line(x0, y0, x1, y1, 1.5f, tr, tg, tb, ta);
                }
            }
            char ctxt[48];
            if (snap.cmd_tether_clamped) {
                snprintf(ctxt, sizeof(ctxt), "COMMAND TETHER (%dM)", static_cast<int>(snap.cmd_radius_m));
            } else {
                snprintf(ctxt, sizeof(ctxt), "CMD VIEW%s (%dM)",
                         snap.cmd_strict ? " STRICT" : "", static_cast<int>(snap.cmd_radius_m));
            }
            d->push_pill_tag(sw * 0.5f, 82.0f, 0.95f * uis, ctxt,
                             snap.cmd_tether_clamped ? 0.96f : 0.42f,
                             snap.cmd_tether_clamped ? 0.68f : 0.84f,
                             snap.cmd_tether_clamped ? 0.24f : 0.52f, 0.92f);
        }

        // 4c. Top-Right (or Dragged) Toolbar & Drawer
        if (lay.collapsed) {
            bool any_on = snap.cover_on || snap.range_on || snap.comms_on || snap.cmd_view_on;
            draw_ui_btn(d, lay.btn_collapse, "QOL",
                        any_on, hov == qol::UiButtonId::Collapse,
                        snap.mouse_down && hov == qol::UiButtonId::Collapse, false,
                        0.94f, 0.76f, 0.28f, uis);
            if (hov == qol::UiButtonId::Collapse) {
                d->push_pill_tag((std::min)(sw - 140.0f, lay.btn_collapse.x + lay.btn_collapse.w * 0.5f - 28.0f),
                                 lay.btn_collapse.y + lay.btn_collapse.h + 14.0f,
                                 0.92f * uis, "EXPAND QOL BAR (DRAG TO MOVE)", 0.94f, 0.76f, 0.28f, 0.92f);
            }
        } else {
            int saved_count = 0;
            for (const auto& bm : snap.bookmarks) {
                if (bm.saved) ++saved_count;
            }
            char cams_lbl[24];
            if (saved_count > 0) snprintf(cams_lbl, sizeof(cams_lbl), "CAMS(%d)", saved_count);
            else                 snprintf(cams_lbl, sizeof(cams_lbl), "MORE");

            draw_ui_btn(d, lay.btn_cover, "COVER",
                        snap.cover_on, hov == qol::UiButtonId::Cover,
                        snap.mouse_down && hov == qol::UiButtonId::Cover, false,
                        0.28f, 0.84f, 0.78f, uis);
            draw_ui_btn(d, lay.btn_los, "LOS",
                        snap.range_on, hov == qol::UiButtonId::Los,
                        snap.mouse_down && hov == qol::UiButtonId::Los, false,
                        0.30f, 0.92f, 0.50f, uis);
            draw_ui_btn(d, lay.btn_rings, "RINGS",
                        snap.rings_on && snap.range_on, hov == qol::UiButtonId::Rings,
                        snap.mouse_down && hov == qol::UiButtonId::Rings, false,
                        0.94f, 0.76f, 0.28f, uis);
            draw_ui_btn(d, lay.btn_comms, "COMMS",
                        snap.comms_on, hov == qol::UiButtonId::Comms,
                        snap.mouse_down && hov == qol::UiButtonId::Comms, false,
                        0.26f, 0.86f, 0.58f, uis);
            draw_ui_btn(d, lay.btn_drawer, cams_lbl,
                        snap.panel_open, hov == qol::UiButtonId::Drawer,
                        snap.mouse_down && hov == qol::UiButtonId::Drawer, false,
                        0.42f, 0.78f, 0.96f, uis);
            draw_ui_btn(d, lay.btn_collapse, "-",
                        false, hov == qol::UiButtonId::Collapse,
                        snap.mouse_down && hov == qol::UiButtonId::Collapse, false,
                        0.82f, 0.84f, 0.76f, uis);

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
                        tip = "TERRAIN RANGE RINGS [ALT+G] | R-CLICK: PRESET";
                        tip_cx = lay.btn_rings.x + lay.btn_rings.w * 0.5f;
                        break;
                    case qol::UiButtonId::Comms:
                        tip = "HQ COMMAND-LINK VISUALIZER [ALT+L]";
                        tip_cx = lay.btn_comms.x + lay.btn_comms.w * 0.5f;
                        tr = 0.26f; tg = 0.86f; tb = 0.58f;
                        break;
                    case qol::UiButtonId::Drawer:
                        tip = "BOOKMARKS, CMD VIEW & OPTIONS [ALT+Q]";
                        tip_cx = lay.btn_drawer.x + lay.btn_drawer.w * 0.5f;
                        tr = 0.42f; tg = 0.78f; tb = 0.96f;
                        break;
                    case qol::UiButtonId::Collapse:
                        tip = "COLLAPSE TOOLBAR (DRAG BAR TO MOVE)";
                        tip_cx = lay.btn_collapse.x - 24.0f;
                        break;
                    default: break;
                }
                if (tip) {
                    float clamped_x = (std::max)(220.0f, (std::min)(sw - 190.0f, tip_cx));
                    d->push_pill_tag(clamped_x, lay.toolbar_bounds.y + lay.toolbar_bounds.h + 14.0f,
                                     0.92f * uis, tip, tr, tg, tb, 0.95f);
                }
            }

            // Dropdown Drawer: Options + Night Optics + Commander View + Feed + Utility + Bookmarks
            if (lay.drawer_open) {
                const auto& db = lay.drawer_bounds;
                d->push_rect(db.x + 2.0f, db.y + 2.0f, db.w, db.h, 0.0f, 0.0f, 0.0f, 0.48f);
                d->push_rect(db.x, db.y, db.w, db.h, 0.05f, 0.07f, 0.06f, 0.93f);
                d->push_rect(db.x, db.y, db.w, 2.0f, 0.94f, 0.76f, 0.28f, 0.96f);
                d->push_border(db.x, db.y, db.w, db.h, 1.0f, 0.36f, 0.44f, 0.36f, 0.78f);

                draw_ui_btn(d, lay.btn_nat_cover, "NAT COVER",
                            snap.show_natural_cover, hov == qol::UiButtonId::NatCover,
                            snap.mouse_down && hov == qol::UiButtonId::NatCover, false,
                            0.72f, 0.76f, 0.52f, uis);
                draw_ui_btn(d, lay.btn_cam_pins, "CAM PINS",
                            snap.show_world_markers, hov == qol::UiButtonId::CamPins,
                            snap.mouse_down && hov == qol::UiButtonId::CamPins, false,
                            0.42f, 0.78f, 0.96f, uis);
                draw_ui_btn(d, lay.btn_optics, snap.optics_style < 0 ? "OPTICS(A)" : "OPTICS",
                            snap.optics_on, hov == qol::UiButtonId::Optics,
                            snap.mouse_down && hov == qol::UiButtonId::Optics, false,
                            0.94f, 0.76f, 0.28f, uis);

                draw_ui_btn(d, lay.btn_optics_night, "NIGHT RET",
                            snap.optics_night_glow, hov == qol::UiButtonId::OpticsNight,
                            snap.mouse_down && hov == qol::UiButtonId::OpticsNight, false,
                            0.98f, 0.56f, 0.16f, uis);
                const char* cmd_lbl = snap.cmd_strict ? "CMD(STR)" : "CMD VIEW";
                draw_ui_btn(d, lay.btn_cmd_view, cmd_lbl,
                            snap.cmd_view_on, hov == qol::UiButtonId::CmdView,
                            snap.mouse_down && hov == qol::UiButtonId::CmdView, false,
                            0.42f, 0.84f, 0.52f, uis);
                draw_ui_btn(d, lay.btn_battle_feed, "FEED",
                            snap.feed_on, hov == qol::UiButtonId::BattleFeed,
                            snap.mouse_down && hov == qol::UiButtonId::BattleFeed, false,
                            0.96f, 0.66f, 0.24f, uis);

                draw_ui_btn(d, lay.btn_prev_cam, "BACK CAM [ALT+B]",
                            false, hov == qol::UiButtonId::PrevCam,
                            snap.mouse_down && hov == qol::UiButtonId::PrevCam, snap.map_open,
                            0.42f, 0.78f, 0.96f, uis);
                draw_ui_btn(d, lay.btn_cmd_hop, "HOP HQ [ALT+H]",
                            false, hov == qol::UiButtonId::CmdHop,
                            snap.mouse_down && hov == qol::UiButtonId::CmdHop, snap.map_open,
                            0.42f, 0.84f, 0.52f, uis);

                d->push_text(db.x + 10.0f * uis, lay.btn_prev_cam.y + 26.0f * uis, 0.95f * uis,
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
                                0.42f, 0.78f, 0.96f, uis);
                    draw_ui_btn(d, lay.btn_cam_set[i], "SET",
                                false, hov == s_id, snap.mouse_down && hov == s_id, snap.map_open,
                                0.94f, 0.76f, 0.28f, uis);
                }

                d->push_text(db.x + 10.0f * uis, db.y + db.h - 32.0f * uis, 0.86f * uis,
                             "ALT+C/R/G/L/F/M/O/N | ALT+J ALERTS", 0.68f, 0.74f, 0.68f, 0.86f);
                d->push_text(db.x + 10.0f * uis, db.y + db.h - 18.0f * uis, 0.86f * uis,
                             "R-OPTICS: STYLE | R-CMD: STRICT | DRAG BAR", 0.68f, 0.74f, 0.68f, 0.86f);
            }
        }
    }

    // 4d. Historical WW2 Binocular Reticle (when in-game binoculars active)
    if (!snap.map_open && snap.optics_on && snap.binoc_mode != 0) {
        render_binocular_reticle(d, sw, sh, snap.resolved_optics_style, snap.cam_azimuth_deg,
                                 snap.optics_mil_px, snap.optics_night_glow,
                                 snap.has_optics_range, snap.optics_range_m,
                                 snap.optics_style < 0);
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
    d->push_text(x, y + 2.0f, 1.10f, "TACTICAL QOL OVERLAY (ALT+Q FOR DRAWER)", 0.94f, 0.76f, 0.28f, alpha);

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

    float by2 = by + bh + 6.0f;
    if (d->ui_button(x, by2, bw, bh, "COMMS [ALT+L]", 1.00f,
                     0.26f, 0.86f, 0.58f, qol::is_comms_on(), false, alpha)) {
        qol::toggle_comms();
    }
    if (d->ui_button(x + bw + 6.0f, by2, bw, bh, "OPTICS [ALT+O]", 1.00f,
                     0.94f, 0.76f, 0.28f, qol::is_optics_on(), false, alpha)) {
        qol::toggle_optics();
    }
    if (d->ui_button(x + (bw + 6.0f) * 2.0f, by2, bw, bh, "CMD VIEW [ALT+M]", 1.00f,
                     0.42f, 0.84f, 0.52f, qol::is_cmd_view_on(), false, alpha)) {
        qol::toggle_cmd_view();
    }
    if (d->ui_button(x + (bw + 6.0f) * 3.0f, by2, bw, bh, "FEED [ALT+F]", 1.00f,
                     0.96f, 0.66f, 0.24f, qol::is_feed_on(), false, alpha)) {
        qol::toggle_feed();
    }
    return 94.0f;
}

} // namespace gtmf::qol_overlay
