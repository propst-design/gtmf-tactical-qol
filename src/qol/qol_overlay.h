#pragma once
#include "../../../gtmf_mod_manager/sdk/gtmf_plugin_api.h"

namespace gtmf::qol_overlay {

void render_world_overlay(const GtmfOverlayDrawV1* d, bool is_tacgame);
float render_battle_tab(const GtmfOverlayDrawV1* d, float x, float y, float w, float alpha,
                        bool is_tacgame, bool battle_started);

} // namespace gtmf::qol_overlay
