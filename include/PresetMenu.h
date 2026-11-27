// The PRESET picker as a tree of pop-out lists, and the mouse-wheel order. Pure code (no Windows), so
// the tests check it; tools\leia_app_win.cpp turns the tree into native menus.
//
// Top level: USER (the saved presets, which only ever appear inside this pop-out), a line, then one
// pop-out per built-in group in the order the library lists them (docs\PRESET_LIBRARY.md). A list longer than kPresetMenuMax is split so no
// pop-out is taller than the screen or needs scroll arrows: a built-in group by its musical sub-type
// (the scale, or "Lead-ins" for LEAD TO presets, or "Parallel chords" for FREE ones); anything still
// too long, and USER, by name ranges ("A-F"). Inside a pop-out the entries are alphabetical.
#pragma once

#include "ChordPresets.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace chordsgui {

inline constexpr size_t kPresetMenuMax = 24;  // entries in one pop-out at most

struct PresetRef {
    bool builtin = false;
    size_t index = 0;  // into the saved names, or into kBuiltinPresets
};

struct PresetMenuNode {
    std::string label;      // "Jazz (85)", "Major (10)", or a preset's name
    int leaf = -1;          // an entry: its place in PresetMenu::order; -1 for a pop-out or a line
    bool separator = false;
    bool grayed = false;
    bool checked = false;   // the current preset, and every pop-out on the way to it
    std::vector<PresetMenuNode> kids;
};

struct PresetMenu {
    PresetMenuNode root;
    std::vector<PresetRef> order;  // every preset once, in menu order: the mouse-wheel order
    int current = -1;              // place of the current preset in order, or -1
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

inline std::string withCount(const std::string& label, size_t n) { return label + " (" + std::to_string(n) + ")"; }

inline char initial(const std::string& s) {
    return s.empty() ? '?' : static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
}

// Entries (already sorted) as nodes; split into name ranges when there are too many.
inline std::vector<PresetMenuNode> entries(const std::vector<PresetMenuNode>& items) {
    if (items.size() <= kPresetMenuMax) return items;
    size_t chunk = kPresetMenuMax;
    while ((items.size() + chunk - 1) / chunk > kPresetMenuMax) chunk *= kPresetMenuMax;
    const size_t parts = (items.size() + chunk - 1) / chunk;
    const size_t even = (items.size() + parts - 1) / parts;  // equal-sized parts read better
    std::vector<PresetMenuNode> out;
    for (size_t a = 0; a < items.size(); a += even) {
        const size_t b = std::min(items.size(), a + even);
        PresetMenuNode range;
        const char x = initial(items[a].label), y = initial(items[b - 1].label);
        range.label = x == y ? std::string(1, x) : std::string(1, x) + "-" + std::string(1, y);
        range.kids = entries(std::vector<PresetMenuNode>(items.begin() + static_cast<std::ptrdiff_t>(a),
                                                          items.begin() + static_cast<std::ptrdiff_t>(b)));
        out.push_back(std::move(range));
    }
    return out;
}

// Marks the path to the current entry; returns whether it is below n.
inline bool markPath(PresetMenuNode& n, int current) {
    if (n.leaf >= 0) return n.checked = (n.leaf == current);
    bool any = false;
    for (PresetMenuNode& k : n.kids) any = markPath(k, current) || any;
    if (!n.separator) n.checked = any;
    return any;
}

}  // namespace presetmenu_detail

// saved = the saved preset names (listPresets); current = the preset now loaded (a saved name wins
// over a built-in of the same name, as when loading).
inline PresetMenu presetMenu(const std::vector<std::string>& saved, const std::string& current) {
    using namespace presetmenu_detail;
    PresetMenu m;
    auto leafNode = [&](const std::string& label, PresetRef ref) {
        PresetMenuNode n;
        n.label = label;
        n.leaf = static_cast<int>(m.order.size());
        m.order.push_back(ref);
        return n;
    };

    // USER, alphabetical.
    std::vector<size_t> s(saved.size());
    for (size_t i = 0; i < s.size(); ++i) s[i] = i;
    std::sort(s.begin(), s.end(), [&](size_t a, size_t b) { return nameLess(saved[a], saved[b]); });
    PresetMenuNode savedNode;
    savedNode.label = withCount("USER", saved.size());
    std::vector<PresetMenuNode> items;
    for (size_t i : s) {
        items.push_back(leafNode(saved[i], PresetRef{false, i}));
        if (saved[i] == current && m.current < 0) m.current = items.back().leaf;
    }
    if (items.empty()) {
        PresetMenuNode none;
        none.label = "(none yet)";
        none.grayed = true;
        items.push_back(none);
    }
    savedNode.kids = entries(items);
    m.root.kids.push_back(std::move(savedNode));
    PresetMenuNode line;
    line.separator = true;
    m.root.kids.push_back(line);

    // Built-in groups in library order.
    std::vector<std::string> groups;
    for (const BuiltinPreset& b : kBuiltinPresets)
        if (std::find(groups.begin(), groups.end(), b.group) == groups.end()) groups.push_back(b.group);
    const BuiltinPreset* cur = m.current < 0 ? findBuiltin(current) : nullptr;
    for (const std::string& g : groups) {
        struct Item { int sub; std::string subLabel; size_t index; };
        std::vector<Item> in;
        for (size_t i = 0; i < kBuiltinPresetCount; ++i)
            if (g == kBuiltinPresets[i].group) {
                Item it{0, std::string(), i};
                it.sub = subType(kBuiltinPresets[i], it.subLabel);
                in.push_back(it);
            }
        const bool split = in.size() > kPresetMenuMax;
        std::stable_sort(in.begin(), in.end(), [&](const Item& a, const Item& b) {
            if (split && a.sub != b.sub) return a.sub < b.sub;
            return nameLess(kBuiltinPresets[a.index].name, kBuiltinPresets[b.index].name);
        });
        PresetMenuNode group;
        group.label = withCount(g, in.size());
        for (size_t a = 0; a < in.size();) {
            size_t b = a + 1;
            while (split && b < in.size() && in[b].sub == in[a].sub) ++b;
            if (!split) b = in.size();
            std::vector<PresetMenuNode> leaves;
            for (size_t k = a; k < b; ++k) {
                const size_t i = in[k].index;
                leaves.push_back(leafNode(kBuiltinPresets[i].name, PresetRef{true, i}));
                if (cur == &kBuiltinPresets[i]) m.current = leaves.back().leaf;
            }
            if (split) {
                PresetMenuNode sub;
                sub.label = withCount(in[a].subLabel, b - a);
                sub.kids = entries(leaves);
                group.kids.push_back(std::move(sub));
            } else {
                group.kids = entries(leaves);
            }
            a = b;
        }
        if (group.kids.size() > kPresetMenuMax) group.kids = entries(group.kids);  // many sub-types
        m.root.kids.push_back(std::move(group));
    }
    markPath(m.root, m.current);
    m.root.checked = false;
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

// A menu label with '&' doubled, so Windows does not read it as a shortcut letter.
inline std::string menuText(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '&') o += '&';
        o += c;
    }
    return o;
}

}  // namespace chordsgui
