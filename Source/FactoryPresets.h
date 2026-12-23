#pragma once

#include "Parameters.h"
#include "dsp/Phrases.h"

#include <vector>

namespace atmos
{
struct PresetValue
{
    const char* id;
    float actualValue;
};

struct FactoryPreset
{
    const char* name;
    const char* category;
    const char* description;
    std::vector<PresetValue> values;
};

/** Factory presets are stored as sparse overrides on top of defaults::*.
    Motion choice values are Motion indices; cycle values are choice indices.
*/
const std::vector<FactoryPreset>& getFactoryPresets();

/** All parameter values for a preset (defaults filled in), keyed by parameter ID. */
std::vector<PresetValue> getPresetAsFullValues (const FactoryPreset&);

} // namespace atmos
