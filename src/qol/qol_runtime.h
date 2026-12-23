#pragma once
#include "../../../gtmf_mod_manager/sdk/gtmf_plugin_api.h"

namespace gtmf::qol_runtime {

void start(const GtmfPluginLoaderInfoV1* info);
void stop();

} // namespace gtmf::qol_runtime
