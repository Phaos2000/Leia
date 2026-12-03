#include "SmartChordMap.h"
#include <stdio.h>
#include <initializer_list>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static SmartChordSettings make(uint8_t tonic, ScaleMode scale, ChordColour colour, ChordRange range) {
    SmartChordSettings s;
    s.tonic = tonic;
    s.scale = scale;
    s.colour = colour;
    s.range = range;
    return s;
}

static bool contains(const ChordCandidate* list, size_t n, uint8_t root, uint8_t bass, ChordType t) {
    for (size_t i = 0; i < n; ++i)
        if (list[i].root == root && list[i].bass == bass && list[i].type == t) return true;
    return false;
}

static size_t indexOf(const ChordCandidate* list, size_t n, uint8_t root, uint8_t bass, ChordType t) {
    for (size_t i = 0; i < n; ++i)
        if (list[i].root == root && list[i].bass == bass && list[i].type == t) return i;
    return n;
}

static void testThirdStack() {
    const uint8_t mode2[] = {0,1,3,4,6,7,9,10};
    const uint8_t mode3[] = {0,2,3,4,6,7,8,10,11};
    const uint8_t whole[] = {0,2,4,6,8,10};
    const unsigned want2[] = {0x91,0x49,0x91,0x49,0x91,0x49,0x91,0x49};
    const unsigned want3[] = {0x91,0x111,0x91,0x91,0x111,0x91,0x91,0x111,0x91};
    const unsigned wantWhole[] = {0x111,0x111,0x111,0x111,0x111,0x111};
    auto verify = [&](ScaleMode mode, const uint8_t* degrees, const unsigned* expected, unsigned n) {
        for (unsigned tonic=0; tonic<12; ++tonic) {
            SmartChordMap map; CHECK(map.setSettings(make(static_cast<uint8_t>(tonic),mode,ChordColour::Triads,ChordRange::InKey)));
            for (unsigned i=0; i<n; ++i) {
                const uint8_t root=static_cast<uint8_t>((tonic+degrees[i])%12);
                SmartChordMap::Selection sel; CHECK(map.select(root,sel));
                unsigned relative=0;
                for(unsigned pc=0;pc<12;++pc) if(sel.chord.mask & (1u<<pc)) relative |= 1u<<((pc+12-root)%12);
                CHECK(sel.chord.root==root && relative==expected[i]);
            }
        }
    };
    verify(ScaleMode::DiminishedHalfWhole,mode2,want2,8);
    verify(ScaleMode::Messiaen3,mode3,want3,9);
    verify(ScaleMode::WholeTone,whole,wantWhole,6);
    printf("Independent third-stack triad checks: 276 degrees\n");
    for(auto mode : {ScaleMode::DiminishedHalfWhole,ScaleMode::WholeTone}) {
        SmartChordMap map; CHECK(map.setSettings(make(0,mode,ChordColour::Sevenths,ChordRange::InKey)));
        SmartChordMap::Selection sel; CHECK(map.select(0,sel));
        CHECK(sel.chord.mask==(mode==ScaleMode::WholeTone ? 0x511u : 0x491u));
    }
}

static void testExtendedTargets() {
    const uint8_t degrees[] = {0,1,2,3,5,6,7,8,9,11};
    for (uint8_t tonic=0; tonic<12; ++tonic) {
        SmartChordMap map;
        CHECK(map.setSettings(make(tonic,ScaleMode::Messiaen7,ChordColour::Sevenths,ChordRange::InKeyPlusSpice)));
        for (unsigned d=0; d<10; ++d) {
            const uint8_t pc=static_cast<uint8_t>((tonic+degrees[d])%12);
            CHECK(SmartChordMap::degreePc(map.settings(),d)==pc);
            CHECK(map.setTarget(static_cast<uint8_t>(d)));
            CHECK(SmartChordMap::leadTargetPc(map.settings())==pc);
            if (SmartChordMap::leadTargetOffered(map.settings(),d)) {
                ChordCandidate list[8]; const uint8_t dominant=static_cast<uint8_t>((pc+7)%12);
                const size_t n=SmartChordMap::leadChords(map.settings(),dominant,list,8);
                CHECK(contains(list,n,dominant,dominant,ChordType::Dominant7));
            }
        }
        CHECK(!map.setTarget(10));
        CHECK(SmartChordMap::degreePc(map.settings(),10)==0xFF);
        map.setScale(ScaleMode::Major);
        CHECK(SmartChordMap::leadTargetPc(map.settings())==0xFF);
        CHECK(!map.setTarget(7));
        SmartChordMap::Selection sel; CHECK(map.select(tonic,sel));
        CHECK(map.setTarget(kNoLeadTarget));
    }
    printf("Extended scale targets: 120 degree checks passed through test harness\n");
}

int main() {
    testExtendedTargets();
    testThirdStack();
    CHECK(kScaleMasks[static_cast<unsigned>(ScaleMode::Anchihoye)] == 0x263);
    for (unsigned i=0;i<static_cast<unsigned>(ScaleMode::Count);++i)
        for (unsigned j=i+1;j<static_cast<unsigned>(ScaleMode::Count);++j) CHECK(kScaleMasks[i]!=kScaleMasks[j]);
    const unsigned kScales = static_cast<unsigned>(ScaleMode::Count);
    const unsigned kTypes = static_cast<unsigned>(ChordType::Count);

    // Root order is a permutation of all shapes.
    {
        unsigned seen[static_cast<unsigned>(ChordType::Count)]{};
        for (const ChordType t : kSmartRootOrder) ++seen[static_cast<unsigned>(t)];
        for (unsigned t = 0; t < kTypes; ++t) CHECK(seen[t] == 1);
    }

    // Exhaustive structural checks: every tonic x scale x colour x range x key.
    ChordCandidate list[SmartChordMap::kMaxCandidates];
    size_t largest = 0;
    for (unsigned tonic = 0; tonic < 12; ++tonic)
        for (unsigned sc = 0; sc < kScales; ++sc)
            for (unsigned co = 0; co < static_cast<unsigned>(ChordColour::Count); ++co)
                for (unsigned ra = 0; ra < static_cast<unsigned>(ChordRange::Count); ++ra) {
                    const SmartChordSettings s = make(static_cast<uint8_t>(tonic), static_cast<ScaleMode>(sc),
                                                      static_cast<ChordColour>(co), static_cast<ChordRange>(ra));
                    const uint16_t scale = SmartChordMap::scaleMask(s);
                    for (uint8_t key = 0; key < 12; ++key) {
                        const uint8_t eff = SmartChordMap::effectiveKey(s, key);
                        const bool inScale = (scale & (1u << eff)) != 0;
                        const size_t n = SmartChordMap::build(s, eff, list, SmartChordMap::kMaxCandidates);
                        CHECK(n >= 1);                                   // never silent
                        CHECK(n < SmartChordMap::kMaxCandidates);        // cap never reached
                        if (n > largest) largest = n;
                        if (s.range == ChordRange::InKey) CHECK(inScale); // In-key snaps to a scale key
                        size_t spice = 0;
                        for (size_t i = 0; i < n; ++i) {
                            const ChordCandidate& c = list[i];
                            CHECK(c.bass == eff);                       // the key is the bass
                            CHECK(c.mask == SmartHarmony::voicingMask(c.root, c.type));
                            CHECK(c.mask & (1u << c.bass));             // bass is a chord tone
                            if (s.range == ChordRange::InKey) CHECK(SmartChordMap::fits(c.mask, scale));
                            if (c.kind == CandidateKind::Root || c.kind == CandidateKind::Slash)
                                CHECK(SmartChordMap::fits(c.mask, scale));
                            if (c.kind == CandidateKind::Spice) {
                                ++spice;
                                CHECK(c.tag != SpiceTag::None);
                            }
                            if (s.scale == ScaleMode::Chromatic) CHECK(c.kind != CandidateKind::Slash &&
                                                                       c.kind != CandidateKind::Spice);
                            for (size_t j = 0; j < i; ++j)              // de-duplicated
                                CHECK(!(list[j].mask == c.mask && list[j].bass == c.bass));
                        }
                        // Off-scale keys are spice, not silence.
                        if (!inScale) CHECK(spice >= 1);
                        // Scale-key defaults are the diatonic chord at this colour.
                        const size_t d = SmartChordMap::defaultIndex(s, eff, list, n);
                        CHECK(d < n);
                        ChordType expected = ChordType::Major;
                        if (inScale && SmartChordMap::diatonicType(s, eff, s.colour, expected)) {
                            CHECK(list[d].root == eff && list[d].bass == eff && list[d].type == expected);
                            CHECK(list[d].kind == CandidateKind::Root);
                        }
                    }
                }
    printf("largest candidate list: %u of %u\n", static_cast<unsigned>(largest),
           static_cast<unsigned>(SmartChordMap::kMaxCandidates));

    // Every scale key of every diatonic context has a diatonic chord at the triad level.
    for (unsigned tonic = 0; tonic < 12; ++tonic)
        for (unsigned sc = 0; sc < kScales; ++sc) {
            const uint16_t scale = SmartHarmony::scaleMask(static_cast<uint8_t>(tonic), static_cast<ScaleMode>(sc));
            for (uint8_t k = 0; k < 12; ++k) {
                if (!(scale & (1u << k))) continue;
                ChordType t = ChordType::Major;
                CHECK(SmartChordMap::diatonicType(scale, k, ChordColour::Triads, t));
            }
        }

    // C major, colour 7ths: Cmaj7 Dm7 Em7 Fmaj7 G7 Am7 Bm7b5.
    {
        SmartChordMap map;
        CHECK(map.setSettings(make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice)));
        const uint8_t keys[] = {0, 2, 4, 5, 7, 9, 11};
        const ChordType want[] = {ChordType::Major7, ChordType::Minor7, ChordType::Minor7, ChordType::Major7,
                                  ChordType::Dominant7, ChordType::Minor7, ChordType::HalfDiminished7};
        for (unsigned i = 0; i < 7; ++i) {
            SmartChordMap::Selection sel;
            CHECK(map.select(keys[i], sel));
            CHECK(sel.chord.root == keys[i] && sel.chord.bass == keys[i] && sel.chord.type == want[i]);
            CHECK(!sel.custom && !sel.choiceMissing && sel.count >= 2);
        }
        // Lush: C6/9 Dm11 Em7 Fmaj9#11 G13 Am11 Bm7b5.
        map.setColour(ChordColour::Lush);
        const ChordType lush[] = {ChordType::MajorSixNine, ChordType::Minor11, ChordType::Minor7,
                                  ChordType::Major9Sharp11, ChordType::Dominant13, ChordType::Minor11,
                                  ChordType::HalfDiminished7};
        for (unsigned i = 0; i < 7; ++i) {
            SmartChordMap::Selection sel;
            CHECK(map.select(keys[i], sel) && sel.chord.type == lush[i]);
        }
        // Triads: C Dm Em F G Am Bdim.
        map.setColour(ChordColour::Triads);
        const ChordType triads[] = {ChordType::Major, ChordType::Minor, ChordType::Minor, ChordType::Major,
                                    ChordType::Major, ChordType::Minor, ChordType::Diminished};
        for (unsigned i = 0; i < 7; ++i) {
            SmartChordMap::Selection sel;
            CHECK(map.select(keys[i], sel) && sel.chord.type == triads[i]);
        }
    }

    // E key in C major lists root chords first, then inversions with E in the bass.
    {
        const SmartChordSettings s = make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice);
        const size_t n = SmartChordMap::build(s, 4, list, SmartChordMap::kMaxCandidates);
        CHECK(list[0].type == ChordType::Minor && list[0].root == 4);
        const size_t em7 = indexOf(list, n, 4, 4, ChordType::Minor7);
        const size_t cOverE = indexOf(list, n, 0, 4, ChordType::Major);
        const size_t cmaj7OverE = indexOf(list, n, 0, 4, ChordType::Major7);
        // Am7/E has the same notes and bass as C6/E, which is listed first (E is its third; in Am7 E is the fifth).
        const size_t c6OverE = indexOf(list, n, 0, 4, ChordType::Major6);
        CHECK(!contains(list, n, 9, 4, ChordType::Minor7));
        CHECK(!contains(list, n, 7, 4, ChordType::Major6)); // G6/E = Em7
        CHECK(em7 < n && cOverE < n && cmaj7OverE < n && c6OverE < n);
        CHECK(em7 < cOverE && cOverE < c6OverE);
        CHECK(indexOf(list, n, 9, 4, ChordType::Minor) > c6OverE); // Am/E (fifth) after the thirds
        for (size_t i = 0; i < n; ++i)
            if (list[i].kind == CandidateKind::Root) CHECK(i < cOverE);
    }

    // Spice in C major (In key + spice).
    {
        const SmartChordSettings s = make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice);
        size_t n = SmartChordMap::build(s, 1, list, SmartChordMap::kMaxCandidates); // C#/Db
        CHECK(contains(list, n, 9, 1, ChordType::Dominant7));   // A7/C#
        CHECK(contains(list, n, 1, 1, ChordType::Major7));      // Dbmaj7 (Neapolitan)
        CHECK(contains(list, n, 1, 1, ChordType::Dominant7));   // Db7 (tritone sub of G7)
        CHECK(contains(list, n, 1, 1, ChordType::Diminished7)); // C#dim7 (passing to Dm)
        n = SmartChordMap::build(s, 6, list, SmartChordMap::kMaxCandidates);        // F#
        CHECK(contains(list, n, 2, 6, ChordType::Dominant7));   // D7/F#
        CHECK(contains(list, n, 6, 6, ChordType::Diminished7)); // F#dim7
        n = SmartChordMap::build(s, 8, list, SmartChordMap::kMaxCandidates);        // G#/Ab
        CHECK(contains(list, n, 4, 8, ChordType::Dominant7));   // E7/G#
        CHECK(contains(list, n, 8, 8, ChordType::Major7));      // Abmaj7 (borrowed bVI)
        n = SmartChordMap::build(s, 10, list, SmartChordMap::kMaxCandidates);       // Bb
        CHECK(contains(list, n, 10, 10, ChordType::Dominant7)); // Bb7 (borrowed bVII)
        n = SmartChordMap::build(s, 3, list, SmartChordMap::kMaxCandidates);        // Eb
        CHECK(contains(list, n, 3, 3, ChordType::Major7));      // Ebmaj7 (borrowed bIII)
        n = SmartChordMap::build(s, 5, list, SmartChordMap::kMaxCandidates);        // F: borrowed Fm7 appended
        CHECK(contains(list, n, 5, 5, ChordType::Minor7));
        const size_t fm7 = indexOf(list, n, 5, 5, ChordType::Minor7);
        CHECK(fm7 < n && list[fm7].kind == CandidateKind::Spice && list[fm7].tag == SpiceTag::Borrowed);
        // In-key range hides spice on scale keys.
        const SmartChordSettings strict = make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKey);
        n = SmartChordMap::build(strict, 5, list, SmartChordMap::kMaxCandidates);
        CHECK(!contains(list, n, 5, 5, ChordType::Minor7));
        // In-key range: C# uses the nearest scale key (tie goes down to C).
        CHECK(SmartChordMap::effectiveKey(strict, 1) == 0);
        CHECK(SmartChordMap::effectiveKey(strict, 6) == 5);
        CHECK(SmartChordMap::effectiveKey(s, 1) == 1);
        // Anything adds every remaining shape on the key.
        const SmartChordSettings any = make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::Anything);
        n = SmartChordMap::build(any, 1, list, SmartChordMap::kMaxCandidates);
        CHECK(n >= 45);
        CHECK(contains(list, n, 1, 1, ChordType::Minor9));
    }

    // Stored choices are relative to the tonic: a tonic change transposes them.
    {
        SmartChordMap map;
        map.setSettings(make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice));
        SmartChordMap::Selection sel, before;
        CHECK(map.select(4, before));
        CHECK(map.step(4, 2, sel));                       // E: Em7 -> two steps on
        CHECK(sel.custom && sel.index == before.index + 2);
        const ChordCandidate chosen = sel.chord;
        CHECK(map.setTonic(2));                           // D major: the E role moves to F#
        CHECK(map.select(6, sel));
        CHECK(sel.custom && sel.chord.type == chosen.type);
        CHECK(sel.chord.bass == 6 && sel.chord.root == (chosen.root + 2) % 12);
        CHECK(map.select(4, sel) && !sel.custom);         // E in D major is untouched
        // Every tonic carries the choice.
        for (uint8_t t = 0; t < 12; ++t) {
            map.setTonic(t);
            CHECK(map.select(static_cast<uint8_t>((t + 4) % 12), sel) && sel.custom && sel.chord.type == chosen.type);
        }
        // Clamped steps.
        map.setTonic(0);
        CHECK(map.step(0, -100, sel) && sel.index == 0);
        CHECK(map.step(0, 1000, sel) && sel.index == sel.count - 1);
        map.resetKey(0);
        CHECK(map.select(0, sel) && !sel.custom && sel.chord.type == ChordType::Major7);
        CHECK(map.select(4, sel) && sel.custom);
        map.resetAll();
        CHECK(map.select(4, sel) && !sel.custom && sel.chord.type == ChordType::Minor7);
    }

    // Scale change keeps choices that still fit and reports the ones that do not.
    {
        SmartChordMap map;
        map.setSettings(make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKey));
        SmartChordMap::Selection sel;
        map.select(0, sel);
        const size_t maj9 = indexOf(map.list(), map.listSize(), 0, 0, ChordType::Major9);
        CHECK(maj9 < map.listSize());
        CHECK(map.step(0, static_cast<int>(maj9) - static_cast<int>(sel.index), sel));
        CHECK(sel.chord.type == ChordType::Major9 && sel.custom);
        CHECK(map.setScale(ScaleMode::NaturalMinor) == 1);  // Cmaj9 not in C minor
        CHECK(map.select(0, sel) && sel.choiceMissing && !sel.custom && sel.chord.type == ChordType::Minor7);
        CHECK(map.setScale(ScaleMode::Lydian) == 0);         // fits again
        CHECK(map.select(0, sel) && sel.custom && sel.chord.type == ChordType::Major9);
        CHECK(map.setScale(ScaleMode::Major) == 0);
    }

    // Degrees layout.
    {
        const SmartChordSettings c = make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice);
        const uint8_t white[] = {60, 62, 64, 65, 67, 69, 71, 72};
        for (uint8_t w : white) CHECK(SmartChordMap::layoutKey(c, KeyLayout::Degrees, w) == w);
        CHECK(SmartChordMap::layoutKey(c, KeyLayout::Degrees, 61) == 61);
        const SmartChordSettings d = make(2, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKeyPlusSpice);
        CHECK(SmartChordMap::layoutKey(d, KeyLayout::Degrees, 60) == 62);
        CHECK(SmartChordMap::layoutKey(d, KeyLayout::Degrees, 64) == 66);
        CHECK(SmartChordMap::layoutKey(d, KeyLayout::Degrees, 72) == 74);
        const SmartChordSettings penta = make(0, ScaleMode::MajorPentatonic, ChordColour::Sevenths,
                                              ChordRange::InKeyPlusSpice);
        CHECK(SmartChordMap::layoutKey(penta, KeyLayout::Degrees, 69) == 72); // 6th white key wraps
        for (unsigned tonic = 0; tonic < 12; ++tonic)
            for (unsigned sc = 0; sc < kScales; ++sc) {
                const SmartChordSettings s = make(static_cast<uint8_t>(tonic), static_cast<ScaleMode>(sc),
                                                  ChordColour::Sevenths, ChordRange::InKeyPlusSpice);
                const uint16_t scale = SmartChordMap::scaleMask(s);
                int last = -1;
                for (unsigned k = 0; k < 128; ++k) {
                    CHECK(SmartChordMap::layoutKey(s, KeyLayout::Chromatic, static_cast<uint8_t>(k)) == k);
                    const uint8_t out = SmartChordMap::layoutKey(s, KeyLayout::Degrees, static_cast<uint8_t>(k));
                    CHECK(out <= 127);
                    if (s.scale == ScaleMode::Chromatic) { CHECK(out == k); continue; }
                    static const bool black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
                    const bool inScale = (scale & (1u << (out % 12u))) != 0;
                    CHECK(black[k % 12] ? !inScale : inScale);
                    // White keys rise through the scale within the middle range.
                    if (!black[k % 12] && k >= 36 && k <= 96) {
                        CHECK(static_cast<int>(out) > last);
                        last = out;
                    }
                }
            }
    }

    // Invalid input.
    {
        SmartChordSettings bad = make(12, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKey);
        CHECK(SmartChordMap::build(bad, 0, list, SmartChordMap::kMaxCandidates) == 0);
        SmartChordMap map;
        CHECK(!map.setSettings(bad));
        CHECK(!map.setTonic(12));
        SmartChordMap::Selection sel;
        CHECK(!map.select(12, sel));
        CHECK(SmartChordMap::build(make(0, ScaleMode::Major, ChordColour::Sevenths, ChordRange::InKey), 13,
                                   list, SmartChordMap::kMaxCandidates) == 0);
        StoredChordChoice c;
        c.custom = true;
        c.rootOffset = 12;
        CHECK(!map.setChoice(0, c));
    }

    if (failures) { printf("smart chord map: %d failures\n", failures); return 1; }
    printf("smart chord map: ok\n");
    return 0;
}
