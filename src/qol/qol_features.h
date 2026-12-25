#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace gtmf::qol {

struct UnitTrackSnapshot {
    uint32_t handle      = 0;
    bool     is_friendly = false;
    bool     is_vehicle  = false;
    bool     active      = false;
    uint32_t live_men    = 0;
    bool     veh_alive   = false;
    bool     veh_immob   = false;
    bool     veh_gun_out = false;
    float    x           = 0.0f;
    float    y           = 0.0f;
    float    z           = 0.0f;
    uint32_t parent_h    = 0;
    int32_t  link_state  = -1;
    bool     is_spotted  = false; // enemy fog-of-war check (veh+0x75C > 0.05s); true for friendlies
    uint32_t cfg_tr_type = 0;
    bool     is_hq       = false;
};

inline const char* unit_role_label(bool is_vehicle, uint32_t cfg_tr_type, bool is_hq) {
    if (is_vehicle) {
        if (cfg_tr_type == 3u || cfg_tr_type == 7u) return "AT GUN";
        if (cfg_tr_type == 1u || cfg_tr_type == 2u || cfg_tr_type == 9u) return "MG/MORTAR";
        return "ARMOR";
    }
    return is_hq ? "HQ" : "SQUAD";
}

enum class FeedSeverity : uint8_t {
    Info     = 0,
    Contact  = 1,
    Warn     = 2,
    Critical = 3,
};

struct FeedEvent {
    uint32_t     id         = 0;
    FeedSeverity sev        = FeedSeverity::Info;
    std::string  text;
    float        x          = 0.0f;
    float        y          = 0.0f;
    float        z          = 0.0f;
    uint64_t     created_ms = 0;
};

class BattleFeedTracker {
public:
    void reset() {
        prev_.clear();
        events_.clear();
        seen_enemy_veh_.clear();
        last_loss_alert_ms_.clear();
        next_id_ = 1;
        baseline_start_ms_ = 0;
        has_latest_ = false;
        latest_ = FeedEvent{};
    }

    void update(const std::vector<UnitTrackSnapshot>& units, uint64_t now_ms) {
        if (units.empty()) return;
        if (baseline_start_ms_ == 0) {
            baseline_start_ms_ = now_ms;
        }
        const bool warmed_up = (now_ms >= baseline_start_ms_ + 2000);

        // Identify friendly HQs referenced as parent_h by any friendly unit
        std::unordered_map<uint32_t, bool> hq_set;
        for (const auto& u : units) {
            if (u.is_friendly && u.parent_h != 0 && u.parent_h != u.handle) {
                hq_set[u.parent_h] = true;
            }
        }

        for (const auto& u : units) {
            if (!u.handle) continue;
            bool u_is_hq = u.is_hq || (u.is_friendly && hq_set.find(u.handle) != hq_set.end());
            auto it = prev_.find(u.handle);

            if (!warmed_up) {
                prev_[u.handle] = u;
                if (!u.is_friendly && u.is_vehicle && u.veh_alive && u.is_spotted) {
                    seen_enemy_veh_[u.handle] = true;
                }
                continue;
            }

            // 1. New enemy armor / heavy weapon contact (ONLY when genuinely spotted through fog of war)
            if (!u.is_friendly && u.is_vehicle && u.veh_alive && u.active && u.is_spotted) {
                if (seen_enemy_veh_.find(u.handle) == seen_enemy_veh_.end()) {
                    seen_enemy_veh_[u.handle] = true;
                    char msg[64];
                    snprintf(msg, sizeof(msg), "CONTACT: ENEMY %s",
                             unit_role_label(true, u.cfg_tr_type, false));
                    push_event(FeedSeverity::Contact, msg, u.x, u.y, u.z, now_ms);
                }
            }

            if (it == prev_.end()) {
                prev_[u.handle] = u;
                continue;
            }
            const UnitTrackSnapshot& old = it->second;

            // 2. Friendly vehicle / crewed weapon status transitions
            if (u.is_friendly && u.is_vehicle) {
                const char* role = unit_role_label(true, u.cfg_tr_type, false);
                if (old.veh_alive && !u.veh_alive) {
                    char msg[64];
                    if (strcmp(role, "ARMOR") == 0) snprintf(msg, sizeof(msg), "TANK KNOCKED OUT");
                    else                             snprintf(msg, sizeof(msg), "%s DESTROYED", role);
                    push_event(FeedSeverity::Critical, msg, u.x, u.y, u.z, now_ms);
                } else if (u.veh_alive) {
                    if (!old.veh_immob && u.veh_immob) {
                        char msg[64];
                        snprintf(msg, sizeof(msg), "%s IMMOBILIZED",
                                 (strcmp(role, "ARMOR") == 0) ? "TANK" : role);
                        push_event(FeedSeverity::Warn, msg, u.x, u.y, u.z, now_ms);
                    }
                    if (!old.veh_gun_out && u.veh_gun_out) {
                        push_event(FeedSeverity::Warn, "MAIN GUN DISABLED", u.x, u.y, u.z, now_ms);
                    }
                }
            }

            // 3. Friendly infantry squad / HQ casualties
            if (u.is_friendly && !u.is_vehicle) {
                const char* role = unit_role_label(false, u.cfg_tr_type, u_is_hq);
                if (old.live_men >= 1 && u.live_men == 0) {
                    char msg[64];
                    snprintf(msg, sizeof(msg), "%s WIPED OUT", role);
                    push_event(FeedSeverity::Critical, msg, old.x, old.y, old.z, now_ms);
                } else if (u.live_men > 0 && old.live_men > u.live_men) {
                    uint32_t lost = old.live_men - u.live_men;
                    if (lost >= 2 || (old.live_men > 3 && u.live_men <= 3)) {
                        auto cit = last_loss_alert_ms_.find(u.handle);
                        if (cit == last_loss_alert_ms_.end() || (now_ms - cit->second) >= 8000) {
                            last_loss_alert_ms_[u.handle] = now_ms;
                            char msg[64];
                            snprintf(msg, sizeof(msg), "%s HEAVY LOSSES (%u LEFT)", role, u.live_men);
                            push_event(FeedSeverity::Warn, msg, u.x, u.y, u.z, now_ms);
                        }
                    }
                }
            }

            prev_[u.handle] = u;
        }
    }

    std::vector<FeedEvent> active_events(uint64_t now_ms, float max_age_sec = 14.0f, size_t max_count = 4) const {
        std::vector<FeedEvent> out;
        uint64_t max_age_ms = static_cast<uint64_t>(max_age_sec * 1000.0f);
        for (auto it = events_.rbegin(); it != events_.rend() && out.size() < max_count; ++it) {
            if (now_ms >= it->created_ms && (now_ms - it->created_ms) <= max_age_ms) {
                out.push_back(*it);
            }
        }
        return out;
    }

    bool has_latest() const { return has_latest_; }
    FeedEvent latest_event() const { return latest_; }

    size_t event_history_count() const {
        return (std::min)(events_.size(), static_cast<size_t>(8));
    }

    bool get_history_event(size_t reverse_idx, FeedEvent* out) const {
        if (!out || reverse_idx >= event_history_count()) return false;
        *out = events_[events_.size() - 1 - reverse_idx];
        return true;
    }

private:
    void push_event(FeedSeverity sev, const std::string& text, float x, float y, float z, uint64_t now_ms) {
        FeedEvent ev{next_id_++, sev, text, x, y, z, now_ms};
        events_.push_back(ev);
        if (events_.size() > 32) {
            events_.erase(events_.begin(), events_.begin() + (events_.size() - 32));
        }
        latest_ = ev;
        has_latest_ = true;
    }

    std::unordered_map<uint32_t, UnitTrackSnapshot> prev_;
    std::unordered_map<uint32_t, bool>              seen_enemy_veh_;
    std::unordered_map<uint32_t, uint64_t>          last_loss_alert_ms_;
    std::vector<FeedEvent>                          events_;
    uint32_t                                        next_id_ = 1;
    uint64_t                                        baseline_start_ms_ = 0;
    bool                                            has_latest_ = false;
    FeedEvent                                       latest_;
};

// =========================================================================
// Command-Link Visualizer Data Builder
// =========================================================================

struct CommLinkEdge {
    uint32_t squad_h    = 0;
    uint32_t parent_h   = 0;
    float    sx = 0.0f, sy = 0.0f, sz = 0.0f;
    float    px = 0.0f, py = 0.0f, pz = 0.0f;
    int32_t  link_state = -1;
    bool     in_comms   = false;
};

inline void build_comm_links(const std::vector<UnitTrackSnapshot>& units,
                             std::vector<CommLinkEdge>& out_edges,
                             std::vector<uint32_t>& out_hq_handles) {
    out_edges.clear();
    out_hq_handles.clear();

    std::unordered_map<uint32_t, const UnitTrackSnapshot*> by_handle;
    by_handle.reserve(units.size());
    for (const auto& u : units) {
        if (u.is_friendly && u.active && (u.is_vehicle ? u.veh_alive : u.live_men > 0)) {
            by_handle[u.handle] = &u;
        }
    }

    for (const auto& u : units) {
        if (!u.is_friendly || !u.active) continue;
        if (!(u.is_vehicle ? u.veh_alive : u.live_men > 0)) continue;
        if (u.parent_h == 0 || u.parent_h == u.handle) continue;

        auto pit = by_handle.find(u.parent_h);
        if (pit == by_handle.end()) continue;

        const UnitTrackSnapshot* p = pit->second;
        CommLinkEdge e{};
        e.squad_h    = u.handle;
        e.parent_h   = u.parent_h;
        e.sx = u.x; e.sy = u.y; e.sz = u.z;
        e.px = p->x; e.py = p->y; e.pz = p->z;
        e.link_state = u.link_state;
        e.in_comms   = (u.link_state >= 0);
        out_edges.push_back(e);

        if (std::find(out_hq_handles.begin(), out_hq_handles.end(), u.parent_h) == out_hq_handles.end()) {
            out_hq_handles.push_back(u.parent_h);
        }
    }
}

} // namespace gtmf::qol
