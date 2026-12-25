#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gtmf::qol {

constexpr float kPi = 3.14159265358979323846f;

inline bool invert_mat4(const float m[16], float inv_out[16]) {
    float inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];

    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];

    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];

    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (fabsf(det) < 1e-12f) return false;
    float inv_det = 1.0f / det;
    for (int i = 0; i < 16; ++i) inv_out[i] = inv[i] * inv_det;
    return true;
}

inline bool project_world_vp(const float vp[16], float sw, float sh,
                             float wx, float wy, float wz,
                             float* out_sx, float* out_sy) {
    if (!vp || !out_sx || !out_sy || sw <= 0.0f || sh <= 0.0f) return false;
    float cx = wx * vp[0] + wy * vp[4] + wz * vp[8]  + vp[12];
    float cy = wx * vp[1] + wy * vp[5] + wz * vp[9]  + vp[13];
    float cw = wx * vp[3] + wy * vp[7] + wz * vp[11] + vp[15];
    if (cw <= 0.1f) return false;
    *out_sx = (cx / cw * 0.5f + 0.5f) * sw;
    *out_sy = (0.5f - cy / cw * 0.5f) * sh;
    return std::isfinite(*out_sx) && std::isfinite(*out_sy);
}

// =========================================================================
// Cover & Entrenchment Classification
// =========================================================================

enum class CoverTier : uint8_t {
    Natural       = 0,
    Crater        = 1,
    Building      = 2,
    DugTrench     = 3,
    Fortification = 4,
};

struct CoverSlot {
    float     x = 0.0f;
    float     y = 0.0f;
    float     z = 0.0f;
    float     dir_x = 0.0f;
    float     dir_z = 0.0f;
    float     prio = 0.0f;
    float     dist_m = 0.0f;
    float     fade = 1.0f;
    CoverTier tier = CoverTier::Natural;
    bool      is_omni = false;
    bool      has_dir = false;
};

inline const char* cover_tier_name(CoverTier tier) {
    switch (tier) {
        case CoverTier::Fortification: return "FORTIFICATION";
        case CoverTier::DugTrench:     return "DUG TRENCH";
        case CoverTier::Building:      return "BUILDING";
        case CoverTier::Crater:        return "SHELL CRATER";
        case CoverTier::Natural:
        default:                       return "NATURAL COVER";
    }
}

inline bool classify_cover_slot(uint32_t sflags, uint32_t obj_id, float prio, float is_omni, CoverTier* out_tier) {
    if (!out_tier) return false;
    if ((sflags & 0x01u) == 0u) return false; // inactive
    if ((sflags & 0x04u) != 0u) return false; // disabled / collapsed
    if (!std::isfinite(prio)) return false;
    (void)is_omni;

    if (obj_id != 0xFFFFFFFFu) {
        *out_tier = CoverTier::Building;
        return true;
    }
    if ((sflags & 0x02u) == 0u) {
        *out_tier = CoverTier::Natural;
        return true;
    }
    if (prio >= 4.0f) {
        *out_tier = CoverTier::Fortification;
    } else if (prio >= 2.5f) {
        *out_tier = CoverTier::DugTrench;
    } else {
        *out_tier = CoverTier::Crater;
    }
    return true;
}

inline void dedup_and_sort_cover_slots(std::vector<CoverSlot>& slots,
                                       float anchor_x, float anchor_z,
                                       float radius_m, uint32_t max_count) {
    if (radius_m <= 1.0f) radius_m = 1.0f;
    const float r2 = radius_m * radius_m;

    std::vector<CoverSlot> in_range;
    in_range.reserve(slots.size());
    for (auto s : slots) {
        float dx = s.x - anchor_x;
        float dz = s.z - anchor_z;
        float d2 = dx * dx + dz * dz;
        if (d2 > r2) continue;
        s.dist_m = sqrtf(d2);
        in_range.push_back(s);
    }

    // Sort highest tier/prio first so spatial dedup keeps the best cover within 2.5m
    std::sort(in_range.begin(), in_range.end(), [](const CoverSlot& a, const CoverSlot& b) {
        if (a.tier != b.tier) return static_cast<uint8_t>(a.tier) > static_cast<uint8_t>(b.tier);
        if (a.prio != b.prio) return a.prio > b.prio;
        return a.dist_m < b.dist_m;
    });

    constexpr float kDedupDistSq = 2.5f * 2.5f;
    std::vector<CoverSlot> kept;
    kept.reserve(in_range.size());
    for (const auto& s : in_range) {
        bool dup = false;
        for (const auto& k : kept) {
            float dx = s.x - k.x;
            float dz = s.z - k.z;
            if (dx * dx + dz * dz < kDedupDistSq) {
                dup = true;
                break;
            }
        }
        if (!dup) kept.push_back(s);
    }

    // Sort final kept slots closest-first and apply smooth edge fade
    std::sort(kept.begin(), kept.end(), [](const CoverSlot& a, const CoverSlot& b) {
        return a.dist_m < b.dist_m;
    });
    if (max_count > 0 && kept.size() > max_count) {
        kept.resize(max_count);
    }
    const float fade_start = radius_m * 0.72f;
    const float fade_span  = (std::max)(1.0f, radius_m - fade_start);
    for (auto& s : kept) {
        if (s.dist_m <= fade_start) {
            s.fade = 1.0f;
        } else {
            float f = 1.0f - (s.dist_m - fade_start) / fade_span;
            s.fade = (std::max)(0.0f, (std::min)(1.0f, f));
        }
    }
    slots = std::move(kept);
}

// =========================================================================
// Terrain LOS & Hull-Down Evaluation
// =========================================================================

enum class LosStatus : uint8_t {
    TerrainClear    = 0,
    HullDown        = 1,
    RidgeBlocked    = 2,
    BuildingBlocked = 3,
};

struct LosObstacle {
    float x        = 0.0f;
    float y        = 0.0f;
    float z        = 0.0f;
    float radius_m = 4.5f;
    float height_m = 5.5f;
};

struct LosEvaluation {
    LosStatus status       = LosStatus::TerrainClear;
    float     range_m      = 0.0f;
    float     elev_delta_m = 0.0f;
    float     slope_deg    = 0.0f;
    float     block_frac   = 1.0f;
    float     crest_x      = 0.0f;
    float     crest_y      = 0.0f;
    float     crest_z      = 0.0f;
    bool      has_crest    = false;
};

inline LosEvaluation evaluate_terrain_los(const float unit_pos[3],
                                          const float target_pos[3],
                                          bool is_vehicle,
                                          float low_h,
                                          float high_h,
                                          float target_h,
                                          const float* sample_ground_y,
                                          int sample_count,
                                          const LosObstacle* obstacles = nullptr,
                                          size_t obstacle_count = 0) {
    (void)is_vehicle;
    LosEvaluation ev{};
    float dx = target_pos[0] - unit_pos[0];
    float dz = target_pos[2] - unit_pos[2];
    ev.range_m      = sqrtf(dx * dx + dz * dz);
    ev.elev_delta_m = target_pos[1] - unit_pos[1];
    ev.slope_deg    = atan2f(ev.elev_delta_m, (std::max)(ev.range_m, 0.1f)) * (180.0f / kPi);

    if (!sample_ground_y || sample_count <= 0 || ev.range_m < 1.0f) {
        return ev;
    }

    constexpr float kTerrainTol = 0.15f;
    const float high_start = unit_pos[1] + high_h;
    const float low_start  = unit_pos[1] + low_h;
    const float end_y      = target_pos[1] + target_h;

    int high_hit_idx = -1;
    int low_hit_idx  = -1;

    for (int i = 0; i < sample_count; ++i) {
        float t = static_cast<float>(i + 1) / static_cast<float>(sample_count + 1);
        float gy = sample_ground_y[i];
        float ray_hi = high_start + (end_y - high_start) * t;
        float ray_lo = low_start  + (end_y - low_start)  * t;

        if (high_hit_idx < 0 && gy > ray_hi + kTerrainTol) {
            high_hit_idx = i;
            break;
        }
        if (low_hit_idx < 0 && gy > ray_lo + kTerrainTol) {
            low_hit_idx = i;
        }
    }

    float terrain_block_frac = 2.0f;
    if (high_hit_idx >= 0) {
        terrain_block_frac = static_cast<float>(high_hit_idx + 1) / static_cast<float>(sample_count + 1);
    }

    // Check building obstacles along XZ segment (skip buildings within 8m of endpoints)
    float best_obs_t = 2.0f;
    const LosObstacle* best_obs = nullptr;
    if (obstacles && obstacle_count > 0 && ev.range_m > 16.0f) {
        const float seg_len2 = dx * dx + dz * dz;
        for (size_t i = 0; i < obstacle_count; ++i) {
            const LosObstacle& obs = obstacles[i];
            float ox = obs.x - unit_pos[0];
            float oz = obs.z - unit_pos[2];
            if ((ox * ox + oz * oz) < 64.0f) continue; // within 8m of shooter
            float tx = obs.x - target_pos[0];
            float tz = obs.z - target_pos[2];
            if ((tx * tx + tz * tz) < 64.0f) continue; // within 8m of target

            float t = (ox * dx + oz * dz) / seg_len2;
            if (t <= 0.0f || t >= 1.0f) continue;
            float px = unit_pos[0] + dx * t;
            float pz = unit_pos[2] + dz * t;
            float pdx = obs.x - px;
            float pdz = obs.z - pz;
            if ((pdx * pdx + pdz * pdz) <= (obs.radius_m * obs.radius_m)) {
                float ray_hi = high_start + (end_y - high_start) * t;
                if ((obs.y + obs.height_m) > (ray_hi + kTerrainTol) && t < best_obs_t) {
                    best_obs_t = t;
                    best_obs = &obs;
                }
            }
        }
    }

    if (best_obs != nullptr && best_obs_t < terrain_block_frac) {
        ev.status     = LosStatus::BuildingBlocked;
        ev.block_frac = best_obs_t;
        ev.has_crest  = true;
        ev.crest_x    = best_obs->x;
        ev.crest_y    = best_obs->y + best_obs->height_m * 0.5f;
        ev.crest_z    = best_obs->z;
    } else if (high_hit_idx >= 0) {
        float t = terrain_block_frac;
        ev.status     = LosStatus::RidgeBlocked;
        ev.block_frac = t;
        ev.has_crest  = true;
        ev.crest_x    = unit_pos[0] + dx * t;
        ev.crest_y    = sample_ground_y[high_hit_idx];
        ev.crest_z    = unit_pos[2] + dz * t;
    } else if (low_hit_idx >= 0) {
        float t = static_cast<float>(low_hit_idx + 1) / static_cast<float>(sample_count + 1);
        ev.status     = LosStatus::HullDown;
        ev.block_frac = t;
        ev.has_crest  = true;
        ev.crest_x    = unit_pos[0] + dx * t;
        ev.crest_y    = sample_ground_y[low_hit_idx];
        ev.crest_z    = unit_pos[2] + dz * t;
    } else {
        ev.status     = LosStatus::TerrainClear;
        ev.block_frac = 1.0f;
        ev.has_crest  = false;
    }
    return ev;
}

// =========================================================================
// Diegetic Commander View Tether & Compass Azimuth
// =========================================================================

struct Vec2XZ {
    float x = 0.0f;
    float z = 0.0f;
};

struct CommanderClampResult {
    bool  active          = false;
    bool  tether_clamped  = false;
    bool  alt_clamped     = false;
    float out_x           = 0.0f;
    float out_z           = 0.0f;
    float out_h           = 0.0f;
    float nearest_dist_m  = 0.0f;
    float anchor_x        = 0.0f;
    float anchor_z        = 0.0f;
    float proximity_ratio = 0.0f;
};

inline CommanderClampResult clamp_commander_camera(float cam_x, float cam_z, float cam_h,
                                                   const std::vector<Vec2XZ>& friendly_pts,
                                                   float max_radius_m, float max_altitude_m) {
    CommanderClampResult res{};
    res.out_x = cam_x;
    res.out_z = cam_z;
    res.out_h = cam_h;
    if (friendly_pts.empty() || max_radius_m <= 1.0f || max_altitude_m <= 1.0f) {
        return res;
    }
    res.active = true;

    size_t best_idx = 0;
    float best_d2 = 1e30f;
    for (size_t i = 0; i < friendly_pts.size(); ++i) {
        float dx = cam_x - friendly_pts[i].x;
        float dz = cam_z - friendly_pts[i].z;
        float d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            best_d2  = d2;
            best_idx = i;
        }
    }

    float dist = sqrtf(best_d2);
    res.nearest_dist_m  = dist;
    res.anchor_x        = friendly_pts[best_idx].x;
    res.anchor_z        = friendly_pts[best_idx].z;
    res.proximity_ratio = (std::max)(0.0f, dist / max_radius_m);
    if (dist > max_radius_m && dist > 1e-4f) {
        float scale = max_radius_m / dist;
        res.out_x = res.anchor_x + (cam_x - res.anchor_x) * scale;
        res.out_z = res.anchor_z + (cam_z - res.anchor_z) * scale;
        res.tether_clamped = true;
    }

    if (cam_h > max_altitude_m) {
        res.out_h       = max_altitude_m;
        res.alt_clamped = true;
    }
    return res;
}

inline float compute_mil_px_from_vp(const float vp[16], float sh) {
    if (!vp || sh <= 0.0f) return 4.5f;
    float f_y = sqrtf(vp[1] * vp[1] + vp[5] * vp[5] + vp[9] * vp[9]);
    if (!std::isfinite(f_y) || f_y < 0.2f) {
        return (std::max)(4.5f, sh * 0.0082f);
    }
    float px = 0.001f * f_y * (sh * 0.5f);
    return (std::max)(2.5f, (std::min)(sh * 0.032f, px));
}

constexpr uint32_t kSideUssr = 0x52535355u; // 'USSR'
constexpr uint32_t kSideGer  = 0x00524547u; // 'GER\0'

inline int resolve_optics_style(int configured_style, uint32_t player_side) {
    if (configured_style >= 0 && configured_style <= 3) return configured_style;
    if (player_side == kSideUssr) return 1; // Soviet B6x30
    return 0; // German Dienstglas 6x30 default
}

inline float compute_azimuth_deg(float fx, float fz) {
    // +Z = North (0 deg), +X = East (90 deg) in GTMF world space
    float deg = atan2f(fx, fz) * (180.0f / kPi);
    while (deg < 0.0f) deg += 360.0f;
    while (deg >= 360.0f) deg -= 360.0f;
    return deg;
}

inline const char* azimuth_cardinal(float deg) {
    static const char* kCardinals[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int idx = static_cast<int>((deg + 22.5f) / 45.0f) & 7;
    return kCardinals[idx];
}

// =========================================================================
// Armor Facing & Aspect Angle (0 deg = dead ahead, 90 = flank, 180 = rear)
// =========================================================================

inline float compute_aspect_angle_deg(float fwd_x, float fwd_z, float to_target_x, float to_target_z) {
    float flen = sqrtf(fwd_x * fwd_x + fwd_z * fwd_z);
    float tlen = sqrtf(to_target_x * to_target_x + to_target_z * to_target_z);
    if (!std::isfinite(flen) || !std::isfinite(tlen) || flen < 1e-4f || tlen < 1e-4f) {
        return 0.0f;
    }
    float dot = (fwd_x / flen) * (to_target_x / tlen) + (fwd_z / flen) * (to_target_z / tlen);
    dot = (std::max)(-1.0f, (std::min)(1.0f, dot));
    return acosf(dot) * (180.0f / kPi);
}

inline const char* classify_armor_aspect(float deg) {
    if (deg <= 30.0f)  return "FRONT";
    if (deg <= 60.0f)  return "OBLIQUE";
    if (deg <= 120.0f) return "FLANK";
    return "REAR";
}

// =========================================================================
// Customizable Range Rings & LOS Elevation Cross-Section Profile
// =========================================================================

inline std::vector<float> parse_ring_distances(const char* csv) {
    std::vector<float> out;
    if (csv && csv[0]) {
        const char* p = csv;
        while (*p) {
            while (*p && (*p == ',' || *p == ';' || *p == ' ' || *p == '\t')) ++p;
            if (!*p) break;
            char* endp = nullptr;
            float v = strtof(p, &endp);
            if (endp == p) {
                while (*p && *p != ',' && *p != ';' && *p != ' ' && *p != '\t') ++p;
                continue;
            }
            p = endp;
            if (std::isfinite(v) && v >= 25.0f && v <= 4000.0f) {
                out.push_back(v);
            }
        }
    }
    std::sort(out.begin(), out.end());
    std::vector<float> dedup;
    for (float v : out) {
        if (dedup.empty() || fabsf(v - dedup.back()) >= 1.0f) {
            dedup.push_back(v);
            if (dedup.size() >= 6) break;
        }
    }
    if (dedup.empty()) {
        dedup = {250.0f, 500.0f, 1000.0f, 1500.0f};
    }
    return dedup;
}

struct LosElevationProfile {
    float              min_y        = 0.0f;
    float              max_y        = 4.0f;
    float              span_m       = 4.0f;
    std::vector<float> norm_terrain;
    float              norm_start_y = 0.0f;
    float              norm_end_y   = 0.0f;
};

inline LosElevationProfile build_los_elevation_profile(const std::vector<float>& ground_ys,
                                                       float start_eye_y,
                                                       float target_top_y) {
    LosElevationProfile prof;
    if (ground_ys.empty()) return prof;
    float min_v = (std::min)(start_eye_y, target_top_y);
    float max_v = (std::max)(start_eye_y, target_top_y);
    for (float y : ground_ys) {
        if (!std::isfinite(y)) continue;
        if (y < min_v) min_v = y;
        if (y > max_v) max_v = y;
    }
    float span = max_v - min_v;
    if (span < 4.0f) {
        float mid = 0.5f * (min_v + max_v);
        min_v = mid - 2.0f;
        max_v = mid + 2.0f;
        span  = 4.0f;
    }
    auto norm = [&](float y) -> float {
        float t = (y - min_v) / span;
        return (std::max)(0.0f, (std::min)(1.0f, t));
    };
    prof.min_y = min_v;
    prof.max_y = max_v;
    prof.span_m = span;
    prof.norm_terrain.reserve(ground_ys.size());
    for (float y : ground_ys) {
        prof.norm_terrain.push_back(std::isfinite(y) ? norm(y) : 0.0f);
    }
    prof.norm_start_y = norm(start_eye_y);
    prof.norm_end_y   = norm(target_top_y);
    return prof;
}

} // namespace gtmf::qol
