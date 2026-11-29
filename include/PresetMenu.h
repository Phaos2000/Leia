// The PRESET panel's contents (two panes: groups on the left, the chosen group's presets on the right) and
// the mouse-wheel order. Pure code (no Windows), so the tests check it; include\PopupMenuGui.h draws it.
//
// Groups: USER (the saved presets, alphabetical) first, then every built-in group in the order the library
// lists them (docs\PRESET_LIBRARY.md). Inside a built-in group the presets are sorted by their musical
// sub-type (the scale in the SCALE picker's order, then "Lead-ins" for LEAD TO presets, then "Parallel
// chords" for FREE ones), then by name; when a group holds more than one sub-type, each sub-type starts with
// a heading row. Nothing is ever split into further lists: one group is one scrolling list.
#pragma once

#include "ChordPresets.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace chordsgui {

struct PresetRef {
    bool builtin = false;
    size_t index = 0;  // into the saved names, or into kBuiltinPresets
};

// One row of a group's list: a preset (leaf = its place in PresetMenu::order) or a sub-type heading.
struct PresetRow {
    std::string label;     // the preset's name, or the heading ("Major", "Lead-ins")
    int leaf = -1;         // a preset: its place in PresetMenu::order; -1 for a heading
    bool heading = false;
};

struct PresetGroup {
    std::string label;     // "USER", "Jazz"...
    size_t count = 0;      // presets in it (headings not counted)
    std::vector<PresetRow> rows;
};

struct PresetMenu {
    std::vector<PresetGroup> groups;  // USER first, then the built-in groups
    std::vector<PresetRef> order;     // every preset once, in panel order: the mouse-wheel order
    int current = -1;                 // place of the current preset in order, or -1
    int currentGroup = 0;             // the group holding it (USER when there is none)
    int currentRow = -1;              // its row in that group, or -1
};

namespace presetmenu_detail {

inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline bool nameLess(const std::string& a, const std::string& b) {
    const std::string la = lower(a), lb = lower(b);
    return la != lb ? la < lb : a < b;
}

inline std::string valueOf(const char* text, const char* key) {
    const std::string t = text;
    size_t start = 0;
    while (start < t.size()) {
        size_t end = t.find('\n', start);
        if (end == std::string::npos) end = t.size();
        const std::string line = t.substr(start, end - start);
        start = end + 1;
        if (lineKey(line) == key) return line.substr(line.find('=') + 1);
    }
    return std::string();
}

// The sub-type of a built-in and its place in the sub-type order: the scales in the SCALE picker's
// order, then Lead-ins, then Parallel chords.
inline int subType(const BuiltinPreset& b, std::string& label) {
    constexpr int kScales = static_cast<int>(ScaleMode::Count);
    if (valueOf(b.text, "mode") == "free") { label = "Parallel chords"; return kScales + 1; }
    const std::string target = valueOf(b.text, "target");
    if (!target.empty() && target != "off") { label = "Lead-ins"; return kScales; }
    ScaleMode m = ScaleMode::Major;
    tryParseScale(valueOf(b.text, "scale"), m);
    label = kScaleLongNames[static_cast<unsigned>(m)];
    return static_cast<int>(m);
}

inline char initial(const std::string& s) {
    return s.empty() ? '?' : static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
}

}  // namespace presetmenu_detail

// saved = the saved preset names (listPresets); current = the preset now loaded (a saved name wins
// over a built-in of the same name, as when loading).
inline PresetMenu presetMenu(const std::vector<std::string>& saved, const std::string& current) {
    using namespace presetmenu_detail;
    PresetMenu m;
    auto addLeaf = [&](PresetGroup& g, const std::string& label, PresetRef ref, bool isCurrent) {
        PresetRow r;
        r.label = label;
        r.leaf = static_cast<int>(m.order.size());
        m.order.push_back(ref);
        if (isCurrent && m.current < 0) {
            m.current = r.leaf;
            m.currentGroup = static_cast<int>(m.groups.size());
            m.currentRow = static_cast<int>(g.rows.size());
        }
        g.rows.push_back(r);
        ++g.count;
    };

    // USER, alphabetical.
    std::vector<size_t> s(saved.size());
    for (size_t i = 0; i < s.size(); ++i) s[i] = i;
    std::sort(s.begin(), s.end(), [&](size_t a, size_t b) { return nameLess(saved[a], saved[b]); });
    PresetGroup user;
    user.label = "USER";
    for (size_t i : s) addLeaf(user, saved[i], PresetRef{false, i}, saved[i] == current);
    m.groups.push_back(std::move(user));

    // Built-in groups in library order.
    std::vector<std::string> names;
    for (const BuiltinPreset& b : kBuiltinPresets)
        if (std::find(names.begin(), names.end(), b.group) == names.end()) names.push_back(b.group);
    const BuiltinPreset* cur = m.current < 0 ? findBuiltin(current) : nullptr;
    for (const std::string& name : names) {
        struct Item { int sub; std::string subLabel; size_t index; };
        std::vector<Item> in;
        for (size_t i = 0; i < kBuiltinPresetCount; ++i)
            if (name == kBuiltinPresets[i].group) {
                Item it{0, std::string(), i};
                it.sub = subType(kBuiltinPresets[i], it.subLabel);
                in.push_back(it);
            }
        std::stable_sort(in.begin(), in.end(), [&](const Item& a, const Item& b) {
            if (a.sub != b.sub) return a.sub < b.sub;
            return nameLess(kBuiltinPresets[a.index].name, kBuiltinPresets[b.index].name);
        });
        bool mixed = false;
        for (const Item& it : in) mixed = mixed || it.sub != in.front().sub;
        PresetGroup g;
        g.label = name;
        for (size_t k = 0; k < in.size(); ++k) {
            if (mixed && (k == 0 || in[k].sub != in[k - 1].sub)) {
                PresetRow h;
                h.label = in[k].subLabel;
                h.heading = true;
                g.rows.push_back(h);
            }
            const size_t i = in[k].index;
            addLeaf(g, kBuiltinPresets[i].name, PresetRef{true, i}, cur == &kBuiltinPresets[i]);
        }
        m.groups.push_back(std::move(g));
    }
    return m;
}

// The preset the mouse wheel goes to: notches > 0 (wheel up) is the one before, < 0 the one after,
// wrapping at the ends. With no current preset, wheel down starts at the first and up at the last.
// Returns a place in order, or -1 when there are no presets at all.
inline int presetWheelStep(const PresetMenu& m, int notches) {
    const int n = static_cast<int>(m.order.size());
    if (n == 0 || notches == 0) return m.current;
    if (m.current < 0) return notches < 0 ? 0 : n - 1;
    return ((m.current - notches) % n + n) % n;
}

// A label with '&' doubled, for any Windows text that would read it as a shortcut letter.
inline std::string menuText(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '&') o += '&';
        o += c;
    }
    return o;
}

}  // namespace chordsgui
