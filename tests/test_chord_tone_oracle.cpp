#include "ChordsGui.h"
#include <cstdio>
using namespace chordsgui;
int main() {
    struct F { unsigned letter; int acc; ChordType type; int bass; const char* expected; };
    const F cases[] = {
        {0,0,ChordType::DominantSharp9,-1,"C E G Bb D#"},
        {3,1,ChordType::DominantSharp9,-1,"F# A# C# E Gx"},
        {2,-1,ChordType::DominantSharp9,-1,"Eb G Bb Db F#"},
        {0,1,ChordType::DominantSharp9,-1,"C# E# G# B Dx"},
        {1,-1,ChordType::DominantSharp9,-1,"Db F Ab Cb E"},
        {0,0,ChordType::Dominant13Sharp9,-1,"C E Bb D# A"},
        {0,0,ChordType::Dominant7Sharp9Flat13,-1,"C E Bb D# Ab"},
        {0,0,ChordType::DominantSharp9,3,"D# C E G Bb"},
        {0,0,ChordType::DominantFlat9,-1,"C E G Bb Db"},
        {0,0,ChordType::Dominant13,-1,"C E Bb D A"},
        {0,0,ChordType::Dominant13Sharp11,-1,"C E Bb F# A"},
        {0,0,ChordType::Dominant7Flat9Sharp11,-1,"C E F# Bb Db"},
        {0,0,ChordType::Major9Sharp11,-1,"C E B D F#"},
        {0,0,ChordType::Dominant7Flat13,-1,"C E G Bb Ab"},
        {0,0,ChordType::Dominant7Sharp5,-1,"C E G# Bb"},
        {0,0,ChordType::Diminished7,-1,"C Eb Gb Bbb"},
        {4,1,ChordType::Diminished7,-1,"G# B D F"},
        {0,1,ChordType::Augmented,-1,"C# E# Gx"},
        {0,0,ChordType::Power5,-1,"C G"},
        {0,0,ChordType::Major7,4,"E C G B"},
        {2,0,ChordType::Dominant7,8,"G# E B D"},
        {0,0,ChordType::Quartal,-1,"C F Bb Eb"},
        {0,0,ChordType::SoWhat,-1,"C F Bb Eb G"},
        {0,0,ChordType::KennyBarronMinor11,-1,"C G D Eb Bb F"},
        {0,0,ChordType::Minor,-1,"C Eb G"}
    };
    int failures=0;
    for (const auto& f:cases) {
        SpelledNote n{static_cast<uint8_t>(f.letter),static_cast<int8_t>(f.acc)};
        auto root=static_cast<uint8_t>(spelledPc(n));
        auto bass=f.bass<0?root:static_cast<uint8_t>(f.bass);
        auto got=chordToneText(root,bass,f.type,chordSpeller(plainSpeller(),n,f.type));
        if(got!=f.expected){++failures;std::printf("FAIL expected %s; got %s\n",f.expected,got.c_str());}
    }
    std::printf("Independent chord-tone fixtures: %zu; failures: %d\n",sizeof(cases)/sizeof(cases[0]),failures);
    return failures?1:0;
}