#pragma once
#include "ChordPresets.h"
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace leia::plugin {
struct UserPreset {
    std::string name;
    std::string text;
};

struct EditorState {
    static constexpr unsigned maxUserPresets=256;
    bool light=false;
    bool controlColours=true;
    int zoom=0;
    bool sketchWrap=true;
    std::string presetName;
    tuning::TuningTable tuning;
    chordsgui::ExportPrefs exportPrefs;
    std::vector<UserPreset> userPresets;
};

inline constexpr char panicMessage[]="Leia.Panic.1";
inline constexpr char presetApplyMessage[]="Leia.Preset.Apply.1";
inline constexpr char presetApplyField[]="parameters";

struct PresetParameters {
    static constexpr unsigned count=37;
    uint64_t changed=0;
    std::array<uint32_t,count> values{};
    uint32_t reserved=0;
};
static_assert(sizeof(PresetParameters)==160);
}
