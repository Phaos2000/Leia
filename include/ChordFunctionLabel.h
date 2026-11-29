#pragma once
// Plain-word function labels for SMART chord candidates (host-side display only).
//
// Numeral: Roman numeral of the chord root measured from the tonic against the
// MAJOR scale (so minor keys read i, bIII, bVI, bVII), lower case when the chord
// has a minor third, with a short suffix from the chord type (7, maj7, 9, sus4...).
// Purpose: the chord's standard function name in the key (tonic, dominant, secondary dominant ...).
// Our own wording and rules; nothing here is taken from another product.
#include "ChordEngine.h"
#include "SmartChordDisplay.h"
#include "SmartChordMap.h"
#include <cstring>
#include <string>

namespace mpk225 {

struct ChordFunctionText {
    std::string numeral;  // e.g. "V7/vi", "IV, 3rd in bass", "bVII (borrowed)"
    std::string purpose;  // e.g. "secondary dominant (V of vi)", "subdominant"
    std::string group;    // "Main", "Bass", "Chromatic", "Lead", "Other"
};

namespace function_detail {

enum class Quality { Major, Minor, Diminished, HalfDiminished, Augmented, NoThird };

inline Quality qualityOf(ChordType t) {
    const char* n = kChords[static_cast<unsigned>(t)].name;
    if (!std::strcmp(n, "m7b5") || !std::strcmp(n, "m9b5") || !std::strcmp(n, "m11b5")) return Quality::HalfDiminished;
    if (!std::strncmp(n, "dim", 3)) return Quality::Diminished;
    if (!std::strcmp(n, "aug")) return Quality::Augmented;
    if (!std::strncmp(n, "sus", 3) || std::strstr(n, "sus") || !std::strcmp(n, "5") ||
        !std::strcmp(n, "quartal"))
        return Quality::NoThird;
    if (n[0] == 'm' && std::strncmp(n, "maj", 3) != 0) return Quality::Minor;
    return Quality::Major;
}

inline bool lowerCase(Quality q) {
    return q == Quality::Minor || q == Quality::Diminished || q == Quality::HalfDiminished;
}

// Suffix written after the numeral: "", "7", "maj7", "°7", "ø7", "+", "sus4"...
inline std::string suffixOf(ChordType t) {
    const std::string n = kChords[static_cast<unsigned>(t)].name;
    if (n == "maj" || n == "min") return "";
    if (n == "dim") return "\xC2\xB0";              // °
    if (n == "dim7") return "\xC2\xB0" "7";
    if (n == "dimMaj7") return "\xC2\xB0" "maj7";
    if (n == "m7b5") return "\xC3\xB8" "7";         // ø
    if (n == "m9b5") return "\xC3\xB8" "9";
    if (n == "m11b5") return "\xC3\xB8" "11";
    if (n == "aug") return "+";
    if (n == "quartal") return " quartal";
    if (qualityOf(t) == Quality::Minor) {
        std::string s = n.substr(1);                  // m7 -> 7, mMaj7 -> Maj7
        if (s.compare(0, 3, "Maj") == 0) s = "(maj" + s.substr(3) + ")";
        return s;
    }
    return n;
}

inline const char* romanOf(unsigned interval) {
    static const char* const kRoman[12] = {"I", "bII", "II", "bIII", "III", "IV",
                                           "#IV", "V", "bVI", "VI", "bVII", "VII"};
    return kRoman[interval % 12u];
}

inline std::string numeralText(unsigned interval, bool lower) {
    std::string s = romanOf(interval);
    if (lower)
        for (char& c : s)
            if (c == 'I' || c == 'V') c = static_cast<char>(c + ('a' - 'A'));
    return s;
}

// Numeral of the in-key chord on a pitch class (quality from the scale's own triad).
inline std::string targetNumeral(const SmartChordSettings& s, uint8_t pc) {
    const unsigned interval = (pc + 12u - s.tonic % 12u) % 12u;
    ChordType t = ChordType::Major;
    Quality q = Quality::Major;
    if (SmartChordMap::diatonicType(SmartChordMap::scaleMask(s), pc, ChordColour::Triads, t))
        q = qualityOf(t);
    std::string out = numeralText(interval, lowerCase(q));
    if (q == Quality::Diminished) out += "\xC2\xB0";
    return out;
}

// Name of the in-key triad on a pitch class, e.g. "Am", "C", "Bdim".
inline std::string targetChordName(const SmartChordSettings& s, uint8_t pc) {
    ChordType t = ChordType::Major;
    (void)SmartChordMap::diatonicType(SmartChordMap::scaleMask(s), pc, ChordColour::Triads, t);
    char name[24];
    formatChordName(name, sizeof(name), pc, t, pc);
    return name;
}

inline std::string chordNumeral(const SmartChordSettings& s, uint8_t root, ChordType t) {
    const unsigned interval = (root + 12u - s.tonic % 12u) % 12u;
    return numeralText(interval, lowerCase(qualityOf(t))) + suffixOf(t);
}

// The standard function name of an in-key chord, by its step above the tonic (Q197).
inline const char* purposeOf(unsigned interval, Quality q) {
    switch (interval % 12u) {
        case 0: return "tonic";
        case 1: return q == Quality::Major ? "Neapolitan" : "supertonic";
        case 2: return "supertonic (predominant)";
        case 3: return q == Quality::Major ? "relative major" : "mediant";
        case 4: return "mediant (tonic substitute)";
        case 5: return "subdominant";
        case 6: return q == Quality::Major ? "#IV (raised fourth)" : "raised fourth, leads to V";
        case 7: return "dominant";
        case 8: return "submediant";
        case 9: return q == Quality::Minor ? "relative minor (tonic substitute)" : "submediant";
        case 10: return "subtonic";
        default: return "leading-tone chord";
    }
}
inline std::string bassText(uint8_t root, uint8_t bass, ChordType t) {
    const unsigned iv = (bass + 12u - root) % 12u;
    const Quality q = qualityOf(t);
    if (iv == 3 || iv == 4) return ", 3rd in bass";
    if (iv == 7 || (iv == 6 && (q == Quality::Diminished || q == Quality::HalfDiminished)) ||
        (iv == 8 && q == Quality::Augmented))
        return ", 5th in bass";
    if (iv == 10 || iv == 11 || (iv == 9 && t == ChordType::Diminished7)) return ", 7th in bass";
    return std::string(", bass ") + kTonicNames[bass % 12u];
}

}  // namespace function_detail

inline const char* candidateGroupName(CandidateKind k) {
    switch (k) {
        case CandidateKind::Root: return "Main";
        case CandidateKind::Slash: return "Bass";
        case CandidateKind::Spice: return "Chromatic";
        case CandidateKind::Lead: return "Lead";
        default: return "Other";
    }
}

// Q208: a major chord on the raised 4th (#IV) is listed with the chromatic chords, even in a scale that
// holds its notes (the Lydian scale's own chord on #4 is diminished, not major).
inline bool raisedFourthMajor(const SmartChordSettings& s, const ChordCandidate& c) {
    return (c.root + 12u - s.tonic % 12u) % 12u == 6u && function_detail::qualityOf(c.type) == function_detail::Quality::Major;
}
// The group a candidate is listed under in the chord list.
inline CandidateKind listedKind(const SmartChordSettings& s, const ChordCandidate& c) {
    if ((c.kind == CandidateKind::Root || c.kind == CandidateKind::Slash) && raisedFourthMajor(s, c)) return CandidateKind::Spice;
    return c.kind;
}

inline ChordFunctionText describeFunction(const SmartChordSettings& s, const ChordCandidate& c) {
    using namespace function_detail;
    ChordFunctionText out;
    out.group = candidateGroupName(listedKind(s, c));
    const unsigned interval = (c.root + 12u - s.tonic % 12u) % 12u;
    const Quality q = qualityOf(c.type);
    const std::string slash = c.bass != c.root ? bassText(c.root, c.bass, c.type) : std::string();
    if (c.kind == CandidateKind::Lead) {
        switch (c.tag) {
            case SpiceTag::Secondary: {
                const uint8_t target = static_cast<uint8_t>((c.root + 5u) % 12u);
                out.numeral = "V" + suffixOf(c.type) + "/" + targetNumeral(s, target) + slash;
                out.purpose = "secondary dominant (V of " + targetChordName(s, target) + ")";
                return out;
            }
            case SpiceTag::TritoneSub: {
                const uint8_t target = static_cast<uint8_t>((c.root + 11u) % 12u);
                out.numeral = "subV" + suffixOf(c.type) + "/" + targetNumeral(s, target) + slash;
                out.purpose = "tritone substitute (into " + targetChordName(s, target) + ")";
                return out;
            }
            case SpiceTag::Passing: {
                const uint8_t target = static_cast<uint8_t>((c.root + 1u) % 12u);
                out.numeral = "vii" + suffixOf(c.type) + "/" + targetNumeral(s, target) + slash;
                out.purpose = "leading-tone chord (into " + targetChordName(s, target) + ")";
                return out;
            }
            default: break;
        }
    }
    if (c.kind == CandidateKind::Spice) {
        switch (c.tag) {
            case SpiceTag::Secondary: {
                const uint8_t target = static_cast<uint8_t>((c.root + 5u) % 12u);
                const std::string x = targetNumeral(s, target);
                out.numeral = "V" + suffixOf(c.type) + "/" + x + slash;
                out.purpose = "secondary dominant (V of " + x + ")";
                return out;
            }
            case SpiceTag::TritoneSub: {
                const uint8_t target = static_cast<uint8_t>((c.root + 11u) % 12u);
                const std::string x = targetNumeral(s, target);
                out.numeral = "subV" + suffixOf(c.type) + "/" + x + slash;
                out.purpose = "tritone substitute (into " + x + ")";
                return out;
            }
            case SpiceTag::Neapolitan:
                out.numeral = chordNumeral(s, c.root, c.type) + slash;
                out.purpose = "Neapolitan";
                return out;
            case SpiceTag::Passing: {
                const uint8_t target = static_cast<uint8_t>((c.root + 1u) % 12u);
                const std::string x = targetNumeral(s, target);
                out.numeral = suffixOf(c.type) + " to " + x + slash;
                out.purpose = "passing diminished (into " + x + ")";
                return out;
            }
            case SpiceTag::Borrowed:
                out.numeral = chordNumeral(s, c.root, c.type) + slash;
                out.purpose = "borrowed chord (from the parallel key)";
                return out;
            default:
                out.numeral = chordNumeral(s, c.root, c.type) + slash;
                out.purpose = raisedFourthMajor(s, c) ? purposeOf(interval, q) : "chromatic chord";
                return out;
        }
    }
    out.numeral = chordNumeral(s, c.root, c.type) + slash;
    out.purpose = c.kind == CandidateKind::Other ? "outside the key" : purposeOf(interval, q);
    return out;
}

}  // namespace mpk225
