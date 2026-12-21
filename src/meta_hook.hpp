#pragma once

#include "radio_engine.hpp"

namespace fm {

// Hooks the audio metadata lookup so each station's hash resolves to its settings object.
bool meta_hook_install(LogFn log);
void meta_hook_set_custom_settings(int slot, void* settings);

} // namespace fm
