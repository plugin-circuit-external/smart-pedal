// What the editor (ui.wasm) and the plugin (module.wasm) tell each other beside parameters and states, as frames of the kit's protocol.
#pragma once

#include "model_files.h"

#include <wclap_juce/file_sync.h>
#include <wclap_juce/protocol.h>

namespace smart_pedal_sync
{
enum Type : std::uint8_t
{
    kFile = juce::webclap::protocol::firstPluginType, // both ways: a model of the user, see file_sync.h. To the page when it opens
    kFiles,                                           // module to page: empty, those were all
    kModel,                                           // page to module: the file name of the model to load
    kSwitch                                           // page to module: 1 byte, whether the foot switch is on
};
} // namespace smart_pedal_sync
