#pragma once
#include "qol_math.h"
#include "qol_features.h"
#include <cstdint>
#include <string>
#include <vector>

namespace gtmf::qol {

struct QolConfig {
    bool     master_enabled      = true;
    bool     show_toolbar        = true;
    bool     toolbar_collapsed   = false;
    int      toolbar_x_permil    = -1;
    int      toolbar_y_permil    = -1;
    bool     show_legend         = true;
    bool     cover_on_start      = false;
    bool     show_natural_cover  = true;
    float    cover_radius_m      = 120.0f;
    uint32_t cover_max_markers   = 80;
    float    cover_max_cam_h_m   = 450.0f;

    bool     range_on_start      = false;
    bool     rings_on_start      = true;
    bool     show_elev_profile   = true;
    std::vector<float> ring_distances_m = {250.0f, 500.0f, 1000.0f, 1500.0f};
    float    vehicle_hull_m      = 1.2f;
    float    vehicle_turret_m    = 2.3f;
    float    target_height_m     = 1.8f;
    float    infantry_low_m      = 1.0f;
    float    infantry_eye_m      = 1.6f;

    bool     bookmarks_enabled   = true;
    bool     show_world_markers  = true;

    bool     cmd_view_on_start   = false;
    float    cmd_tether_radius_m = 45.0f;
    float    cmd_max_altitude_m  = 12.0f;
    float    cmd_strict_radius_m = 18.0f;
    float    cmd_strict_alt_m    = 6.0f;

    bool     feed_on_start       = true;
    float    feed_duration_sec   = 14.0f;

    bool     comms_on_start      = false;

    bool     optics_on_start     = true;
    int      optics_style        = -1; // -1 = Auto by player faction
    bool     optics_night_glow   = false;
};

struct WorldPt {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct RangeRing {
    float                radius_m = 0.0f;
    std::vector<WorldPt> pts; // 49 points (closed loop 0..48)
};

struct CameraBookmark {
    bool  saved  = false;
    float x      = 0.0f;
    float y      = 0.0f;
    float z      = 0.0f;
    float height = 40.0f;
    float yaw    = 0.0f;
    float pitch  = 0.6f;
};

struct QolRenderSnapshot {
    bool  master_enabled = true;
    bool  has_cam        = false;
    bool  map_open       = false;
    float cam_height_m   = 0.0f;

    // Cover Inspector
    bool                   cover_on           = false;
    bool                   show_natural_cover = true;
    bool                   has_cover_anchor   = false;
    float                  cover_anchor[3]    = {};
    float                  cover_radius_m     = 120.0f;
    std::vector<CoverSlot> cover_slots;
    bool                   has_hovered_cover  = false;
    CoverSlot              hovered_cover;

    // Rangefinder & LOS
    bool                   range_on         = false;
    bool                   rings_on         = true;
    bool                   show_elev_profile = true;
    bool                   has_unit         = false;
    bool                   has_los          = false;
    bool                   is_vehicle       = false;
    bool                   has_unit_dir     = false;
    float                  unit_pos[3]      = {};
    float                  unit_dir[3]      = {0.0f, 0.0f, 1.0f};
    float                  target_pos[3]    = {};
    float                  los_eye_h_m      = 1.6f;
    float                  los_target_h_m   = 1.8f;
    LosEvaluation          los;
    std::vector<WorldPt>   los_path;
    std::vector<float>     los_ground_ys;
    std::vector<WorldPt>   front_wedge_pts; // terrain-draped +-30 deg frontal-armor arc (12 pts)
    std::vector<RangeRing> rings;

    // Bookmarks
    bool           bookmarks_enabled   = true;
    bool           show_world_markers  = true;
    CameraBookmark bookmarks[4];

    // Diegetic Commander View
    bool                 cmd_view_on         = false;
    bool                 cmd_strict          = false;
    bool                 cmd_tether_active   = false;
    bool                 cmd_tether_clamped  = false;
    float                cmd_radius_m        = 45.0f;
    float                cmd_proximity       = 0.0f;
    float                cmd_anchor[3]       = {};
    std::vector<WorldPt> cmd_tether_ring;

    // Battle Event Feed
    bool                   feed_on       = true;
    float                  feed_dur_sec  = 14.0f;
    std::vector<FeedEvent> feed_events;

    // Command-Link Visualizer
    bool                      comms_on   = false;
    std::vector<CommLinkEdge> comm_links;
    std::vector<WorldPt>      hq_positions;

    // Historical WW2 Binocular Reticle
    bool     optics_on              = true;
    int      optics_style           = -1;
    int      resolved_optics_style  = 0;
    bool     optics_night_glow      = false;
    uint32_t player_side            = 0;
    uint32_t binoc_mode             = 0;
    float    cam_azimuth_deg        = 0.0f;
    float    optics_mil_px          = 4.5f;
    bool     has_optics_range       = false;
    float    optics_range_m         = 0.0f;

    // UI / Toolbar / Legend / Toast
    bool        show_toolbar      = true;
    bool        toolbar_collapsed = false;
    int         toolbar_x_permil  = -1;
    int         toolbar_y_permil  = -1;
    bool        show_legend       = true;
    bool        panel_open        = false;
    bool        menu_open         = false;
    float       mouse_x           = -1.0f;
    float       mouse_y           = -1.0f;
    bool        mouse_down        = false;
    bool        has_toast         = false;
    bool        toast_is_warn     = false;
    float       toast_age_sec     = 0.0f;
    std::string toast_text;
};

void load_config(const char* ini_path_utf8);
void reset_battle_state();

void on_frame_update(void* intereff, void* game_hwnd, bool menu_open, bool window_focused);
QolRenderSnapshot get_render_snapshot();

// UI mouse & screen dimension bridge (used by IAT input hooks & D3D11 overlay)
void set_screen_dims(float sw, float sh);
bool is_pointer_over_ui();
void on_ui_mouse_down(float client_x, float client_y, bool is_right_click);
void on_ui_mouse_up(float client_x, float client_y, bool is_right_click);
void on_ui_mouse_click(float client_x, float client_y, bool is_right_click);
void set_ui_mouse_held(bool held);
bool is_ui_mouse_held();

// Thread-safe runtime toggles (used by hotkeys, toolbar buttons, and F6 -> BATTLE tab UI)
bool is_cover_on();
bool is_natural_cover_on();
bool is_rangefinder_on();
bool is_rings_on();
bool is_panel_open();
bool is_cam_pins_on();
bool is_toolbar_collapsed();
bool is_comms_on();
bool is_optics_on();
int  get_optics_style();
bool is_optics_night_glow();
bool is_cmd_view_on();
bool is_cmd_strict();
bool is_feed_on();

void toggle_cover();
void toggle_natural_cover();
void toggle_rangefinder();
void toggle_rings();
void toggle_panel();
void toggle_cam_pins();
void toggle_toolbar_collapsed();
void toggle_comms();
void toggle_optics();
void cycle_optics_style();
void toggle_optics_night_glow();
void toggle_cmd_view();
void toggle_cmd_strict();
void toggle_feed();

} // namespace gtmf::qol
