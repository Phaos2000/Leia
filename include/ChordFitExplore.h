#pragma once
// Contextual FITS NEXT. The existing rankNext API remains the strict legacy
// reference, including its optional diagnostic unrestricted enumeration.
#include "ChordFit.h"
#include <bitset>

namespace fit_explore_detail {
inline int quality(uint8_t root,uint16_t mask) noexcept {
    const bool major=(mask&(1u<<((root+4)%12)))!=0;
    const bool minor=(mask&(1u<<((root+3)%12)))!=0;
    const bool fifth=(mask&(1u<<((root+7)%12)))!=0;
    return fifth?(major&&!minor?1:minor&&!major?-1:0):0;
}
inline bool dominant(uint8_t root,uint16_t mask) noexcept {
    return quality(root,mask)==1&&(mask&(1u<<((root+10)%12)));
}
struct Candidate {
    uint8_t root=0;
    mpk225::ChordType type=mpk225::ChordType::Major;
    uint16_t mask=0;
    unsigned outside=0, shared=0, motion=0, order=0, typeIndex=0;
    int score=0;
    mpk225::SpiceTag tag=mpk225::SpiceTag::None;
    bool mediant=false,resolution=false;
};
}
inline unsigned rankNextExploration(const FitContext& ctx, const MemoryItem& prev,
                                    mpk225::ChordRange range, FitSuggestion* out,unsigned cap) {
    using namespace mpk225;
    using namespace fit_explore_detail;
    if(!prev.valid()||!prev.count||!out||!cap||ctx.tonic>11||
       unsigned(ctx.scale)>=unsigned(ScaleMode::Count)||
       unsigned(ctx.colour)>=unsigned(ChordColour::Count)||
       unsigned(range)>=unsigned(ChordRange::Count))return 0;
    // Strict mode and the chromatic scale retain the exact previous ordering.
    if(range==ChordRange::InKey||ctx.scale==ScaleMode::Chromatic){
        auto strict=ctx;strict.allowOutside=false;return rankNext(strict,prev,out,cap);
    }
    constexpr unsigned maxCandidates=12*32;
    cap=std::min(cap,maxCandidates);
    const auto scale=SmartHarmony::scaleMask(ctx.tonic,ctx.scale);
    const auto pm=pitchClassMask(prev.notes,prev.count);
    const auto id=identifyChord(prev);
    const bool prevDominant=id.found&&dominant(id.root,pm);
    const int prevQuality=id.found?quality(id.root,pm):0;
    SmartChordSettings settings{};settings.tonic=ctx.tonic;settings.scale=ctx.scale;settings.colour=ctx.colour;settings.range=range;
    ChordCandidate spice[SmartChordMap::kMaxSpice]{};
    const auto ns=SmartChordMap::spiceTable(settings,spice,SmartChordMap::kMaxSpice);
    bool tritone=false;
    if(prevDominant)for(size_t j=0;j<ns;++j)
        if(spice[j].tag==SpiceTag::TritoneSub&&spice[j].root==id.root&&spice[j].mask==pm)tritone=true;
    Candidate candidates[maxCandidates];unsigned n=0;
    const unsigned typeEnd=kColourStart[unsigned(ctx.colour)+1];
    for(unsigned ti=0;ti<typeEnd;++ti)for(uint8_t root=0;root<12;++root){
        auto type=kColourTypes[ti];const auto mask=SmartHarmony::voicingMask(root,type);
        if(!mask||mask==pm)continue;
        Candidate c{};c.root=root;c.type=type;c.mask=mask;c.order=(root+12-ctx.tonic)%12;c.typeIndex=ti;
        c.outside=SmartHarmony::bitCount(uint16_t(mask&~scale));c.shared=SmartHarmony::bitCount(uint16_t(mask&pm));
        c.motion=fit_detail::oneWayMotion(pm,mask)+fit_detail::oneWayMotion(mask,pm);
        const int distance=id.found?(12+root-id.root)%12:-1;
        c.score=100+6*int(c.shared)-3*int(c.motion)+(root==ctx.tonic?4:0);
        if(id.found){if(distance==5)c.score+=10;if(distance==0)c.score-=12;}
        if(c.outside){
            for(size_t j=0;j<ns;++j)
                if(spice[j].root==root&&spice[j].mask==mask){c.tag=spice[j].tag;break;}
            if(c.tag==SpiceTag::None&&id.found&&!prevDominant&&prevQuality&&
               (distance==3||distance==4||distance==8||distance==9)&&
               prevQuality==quality(root,mask)&&!dominant(root,mask)&&c.shared)
                c.mediant=true;
            if(c.tag==SpiceTag::None&&!c.mediant&&range==ChordRange::InKeyPlusSpice)continue;
            // Modal interchange and established functions deserve a gentler
            // chromatic penalty than arbitrary alterations.
            if(c.tag!=SpiceTag::None)c.score+=12-6*int(c.outside);
            else if(c.mediant)c.score-=13*int(c.outside);
            else c.score-=20*int(c.outside);
        }else if(prevDominant&&quality(root,mask)&&(distance==5||(distance==11&&tritone))){
            c.resolution=true;c.score+=42;
        }
        candidates[n++]=c;
    }
    std::sort(candidates,candidates+n,[](const Candidate& a,const Candidate& b){
        if(a.score!=b.score)return a.score>b.score;
        if(a.order!=b.order)return a.order<b.order;
        return a.typeIndex<b.typeIndex;
    });
    // Deduplicate pitch sets before applying the slot policy. A mask is
    // stable across inversions and the better contextual interpretation wins.
    std::bitset<4096> masks;unsigned kept=0;
    for(unsigned i=0;i<n;++i)if(!masks.test(candidates[i].mask)){
        masks.set(candidates[i].mask);candidates[kept++]=candidates[i];
    }
    n=kept;
    unsigned chosen[maxCandidates]{},count=0;std::bitset<maxCandidates> used;uint16_t roots=0;
    auto select=[&](bool outside,unsigned limit){
        for(unsigned pass=0;pass<2&&count<limit;++pass)for(unsigned i=0;i<n&&count<limit;++i){
            const auto& c=candidates[i];if(used.test(i)||bool(c.outside)!=outside)continue;
            if(pass==0&&(roots&(1u<<c.root)))continue;
            used.set(i);roots|=uint16_t(1u<<c.root);chosen[count++]=i;
        }
    };
    // Five cells: SPICE keeps three stable in-key choices, ANYTHING gives
    // three chromatic choices. Scarce categories never leave empty cells.
    unsigned insideLimit=range==ChordRange::InKeyPlusSpice?(cap*3+4)/5:(cap*2+4)/5;
    select(false,insideLimit);select(true,cap);select(false,cap);
    for(unsigned i=0;i<count;++i){
        const auto& c=candidates[chosen[i]];auto& f=out[i];f=FitSuggestion{};
        f.root=c.root;f.type=c.type;f.outside=c.outside;f.shared=c.shared;f.motion=c.motion;f.score=c.score;
        int voiced[12];unsigned v=0;for(unsigned pc=0;pc<12;++pc)if(c.mask&(1u<<pc)){
            const int note=fit_detail::nearestNote(pc,prev.notes,prev.count);
            if(note>=0)voiced[v++]=note;
        }
        std::sort(voiced,voiced+v);
        for(unsigned j=0;j<v&&f.count<MemoryItem::kMaxNotes;++j)f.notes[f.count++]=uint8_t(voiced[j]);
        ChordCandidate candidate{};candidate.root=c.root;candidate.bass=c.root;candidate.type=c.type;candidate.mask=c.mask;
        candidate.kind=c.tag==SpiceTag::None?CandidateKind::Root:CandidateKind::Spice;candidate.tag=c.tag;
        char name[32];formatCandidateName(name,sizeof(name),ctx.tonic,ctx.scale,candidate);f.name=name;
        const auto info=describeFunction(settings,candidate);f.numeral=info.numeral;f.purpose=info.purpose;
        if(c.mediant)f.purpose="chromatic mediant";
        if(c.resolution)f.purpose="dominant resolution";
    }
    return count;
}
