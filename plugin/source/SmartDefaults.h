#pragma once
// Immutable SMART lookup table built before audio processing. Choices are
// encoded as 1 + 12*type + rootOffset (0 is automatic). A compact membership
// bitmap preserves unavailable choices and the standalone fallback semantics.
#include "SmartChordMap.h"
#include "VoicingPlanner.h"
#include <algorithm>
#include <array>
#ifndef LEIA_STATIC_SMART_DEFAULTS
#include <vector>
#include <unordered_map>
#endif
#ifdef LEIA_SMART_DEFAULTS_GENERATOR
#include <cstdio>
#endif
namespace leia::plugin {
constexpr unsigned choiceMax=12*static_cast<unsigned>(mpk225::ChordType::Count);
using SmartChoices=std::array<uint16_t,12>;
struct SmartConfig {
    mpk225::SmartChordSettings settings{};
    mpk225::VoicingStyle style=mpk225::VoicingStyle::Close;
    mpk225::KeyLayout layout=mpk225::KeyLayout::Chromatic;
    bool smart=false;
    SmartChoices choices{};
};
class SmartDefaults {
    using Map=mpk225::SmartChordMap;
    static constexpr unsigned scales=static_cast<unsigned>(mpk225::ScaleMode::Count);
    static constexpr unsigned colours=static_cast<unsigned>(mpk225::ChordColour::Count);
    static constexpr unsigned ranges=static_cast<unsigned>(mpk225::ChordRange::Count);
    static constexpr unsigned targets=mpk225::kMaxLeadTarget+1;
    // Defaults and basses vary by context; membership and spice tags often
    // do not. Intern the immutable membership/tag payload, retaining exact
    // per-context defaults. The hash index exists only during construction.
    struct Payload {
        std::array<uint64_t,(choiceMax+64)/64> offered{};
        uint16_t tagsCount=0;
        uint32_t tagsStart=0;
        bool has(unsigned code) const noexcept {
            return code&&code<=choiceMax&&(offered[code/64]&(uint64_t(1)<<(code%64)));
        }
    };
    // 17 bits cover even one unique payload for every canonical entry,
    // 10 bits cover every choice code, and 4 bits cover the 12 basses.
    // Logical fields only: this structure is never serialized.
    struct Entry {
        uint32_t payload:17;
        uint32_t defaultCode:10;
        uint32_t bass:4;
    };
    static constexpr size_t entryCount=scales*ranges*targets*colours*12;
    static_assert(entryCount<=(1u<<17)&&sizeof(Entry)==sizeof(uint32_t));
#ifdef LEIA_STATIC_SMART_DEFAULTS
    const Entry* table_;
    const Payload* payloads_;
    const uint16_t* tags_;
    SmartDefaults() noexcept;
    const uint16_t* tagData() const noexcept { return tags_; }
#else
    std::array<Entry,entryCount> table_{};
    std::vector<Payload> payloads_;
    std::vector<uint16_t> tags_;
    const uint16_t* tagData() const noexcept { return tags_.data(); }
#endif
    static constexpr unsigned codeBits=10,codeMask=(1u<<codeBits)-1;
    static_assert(choiceMax<=codeMask);
    static unsigned index(unsigned scale,unsigned range,unsigned target,unsigned colour,unsigned key) noexcept {
        return (((scale*ranges+range)*targets+target)*colours+colour)*12+key;
    }
#ifndef LEIA_STATIC_SMART_DEFAULTS
    static unsigned encode(const mpk225::ChordCandidate& c) noexcept {
        return 1+12*static_cast<unsigned>(c.type)+(c.root+12u-c.bass)%12u;
    }
    using PayloadIndex=std::unordered_multimap<uint64_t,uint32_t>;
    uint32_t intern(const mpk225::ChordCandidate* list,size_t n,PayloadIndex& byHash){
        Payload p{};
        std::array<uint16_t,Map::kMaxCandidates> tags{};
        for(size_t i=0;i<n;++i){
            const unsigned code=encode(list[i]);
            p.offered[code/64]|=uint64_t(1)<<(code%64);
            if(list[i].tag!=mpk225::SpiceTag::None)
                tags[p.tagsCount++]=static_cast<uint16_t>(code|(unsigned(list[i].tag)<<codeBits));
        }
        std::sort(tags.begin(),tags.begin()+p.tagsCount,
            [](uint16_t a,uint16_t b){return (a&codeMask)<(b&codeMask);});
        uint64_t hash=14695981039346656037ull;
        for(auto w:p.offered)hash=(hash^w)*1099511628211ull;
        for(unsigned i=0;i<p.tagsCount;++i)hash=(hash^tags[i])*1099511628211ull;
        const auto matches=byHash.equal_range(hash);
        for(auto i=matches.first;i!=matches.second;++i){
            const auto& old=payloads_[i->second];
            // Never use a hash collision as equality: tag and membership
            // semantics must be bit-exact, including unavailable choices.
            if(old.offered==p.offered&&old.tagsCount==p.tagsCount&&
                std::equal(tags.begin(),tags.begin()+p.tagsCount,tags_.begin()+old.tagsStart))
                return i->second;
        }
        const auto id=static_cast<uint32_t>(payloads_.size());
        p.tagsStart=static_cast<uint32_t>(tags_.size());
        tags_.insert(tags_.end(),tags.begin(),tags.begin()+p.tagsCount);
        payloads_.push_back(p);
        byHash.emplace(hash,id);
        return id;
    }
    SmartDefaults(){
        {
            PayloadIndex byHash;
            for(unsigned s=0;s<scales;++s) for(unsigned r=0;r<ranges;++r)
            for(unsigned l=0;l<targets;++l) for(unsigned c=0;c<colours;++c){
                mpk225::SmartChordSettings settings{};
                settings.scale=static_cast<mpk225::ScaleMode>(s);
                settings.range=static_cast<mpk225::ChordRange>(r);
                settings.colour=static_cast<mpk225::ChordColour>(c);
                settings.target=l?static_cast<uint8_t>(l-1):mpk225::kNoLeadTarget;
                auto* entries=table_.data()+index(s,r,l,c,0);
                // An unresolved lead degree contributes no lead chords,
                // exactly like Off. Reuse that already-built context.
                if(l&&Map::leadTargetPc(settings)>11){
                    std::copy_n(table_.data()+index(s,r,0,c,0),12,entries);
                    continue;
                }
                std::array<const Entry*,12> byBass{};
                for(unsigned k=0;k<12;++k){
                    auto& e=entries[k];
                    e.bass=Map::effectiveKey(settings,static_cast<uint8_t>(k));
                    // Off-scale keys can borrow the identical list and
                    // default, while the caller still supplies its own choice.
                    if(byBass[e.bass]){e=*byBass[e.bass];continue;}
                    mpk225::ChordCandidate list[Map::kMaxCandidates]{};
                    const auto n=Map::build(settings,e.bass,list,Map::kMaxCandidates);
                    if(!n)continue;
                    e.payload=intern(list,n,byHash);
                    e.defaultCode=static_cast<uint16_t>(encode(list[Map::defaultIndex(settings,e.bass,list,n)]));
                    byBass[e.bass]=&e;
                }
            }
        }
        payloads_.shrink_to_fit();
        tags_.shrink_to_fit();
    }
#endif
public:
    static const SmartDefaults& prepare(){static const SmartDefaults table;return table;}
#ifdef LEIA_SMART_DEFAULTS_GENERATOR
    // Build tool only. Emit deterministic initialized read-only arrays, preserving
    // every canonical entry, interned payload and spice tag from the normal builder.
    bool writeSource(std::FILE* f) const {
        std::fputs("// Generated from SmartChordMap by generate_smart_defaults. Do not edit.\n"
                   "#include \"SmartDefaults.h\"\nnamespace leia::plugin {\n"
                   "SmartDefaults::SmartDefaults() noexcept {\n"
                   "static constexpr Entry entries[] = {\n",f);
        for(const auto& e:table_)
            std::fprintf(f,"{%u,%u,%u},\n",unsigned(e.payload),unsigned(e.defaultCode),unsigned(e.bass));
        std::fputs("};\nstatic_assert(sizeof(entries)/sizeof(entries[0])==entryCount);\n"
                   "static constexpr Payload payloads[] = {\n",f);
        for(const auto& p:payloads_) {
            std::fputs("{{",f);
            for(auto w:p.offered)std::fprintf(f,"0x%016llxull,",static_cast<unsigned long long>(w));
            std::fprintf(f,"},%u,%u},\n",unsigned(p.tagsCount),unsigned(p.tagsStart));
        }
        std::fputs("};\nstatic constexpr uint16_t tags[] = {\n",f);
        unsigned n=0;
        for(auto t:tags_){std::fprintf(f,"%u,",unsigned(t));if(!(++n%24))std::fputc('\n',f);}
        // A C++ array cannot have zero size; the sentinel is never indexed.
        std::fputs("0};\ntable_=entries;payloads_=payloads;tags_=tags;\n}\n}\n",f);
        return !std::ferror(f);
    }
#endif
    bool select(const mpk225::SmartChordSettings& s,uint8_t key,mpk225::ChordCandidate& out,
                unsigned choice=0,bool* missing=nullptr)const noexcept{
        if(!Map::valid(s)||key>=12)return false;
        unsigned l=s.target==mpk225::kNoLeadTarget?0:1u+s.target;
        const auto& e=table_[index(static_cast<unsigned>(s.scale),static_cast<unsigned>(s.range),
                                  l,static_cast<unsigned>(s.colour),(key+12u-s.tonic)%12u)];
        if(!e.defaultCode)return false;
        const auto& payload=payloads_[e.payload];
        bool available=payload.has(choice);
        if(missing)*missing=choice&&!available;
        unsigned code=available?choice:e.defaultCode;
        if(!code)return false;
        const auto first=tagData()+payload.tagsStart,end=first+payload.tagsCount;
        const auto tag=std::lower_bound(first,end,code,[](uint16_t t,unsigned c){return (t&codeMask)<c;});
        out.tag=tag!=end&&(*tag&codeMask)==code?static_cast<mpk225::SpiceTag>(*tag>>codeBits):mpk225::SpiceTag::None;
        --code;
        out.bass=static_cast<uint8_t>((e.bass+s.tonic)%12u);
        out.root=static_cast<uint8_t>((out.bass+code%12)%12u);
        out.type=static_cast<mpk225::ChordType>(code/12);
        return true;
    }
    // A caller which already selected a candidate for its display can use
    // that same candidate and mapped pitch for voicing, without a second lookup.
    static mpk225::VoicedChord voiceSelected(const SmartConfig& c,uint8_t t,const mpk225::ChordCandidate* chord,
                                            mpk225::VoicedChord& previous)noexcept {
        const uint8_t low=c.style==mpk225::VoicingStyle::Original?0:(t>12?static_cast<uint8_t>(t-12):0);
        const uint8_t high=c.style==mpk225::VoicingStyle::Original?127:(t<99?static_cast<uint8_t>(t+28):127);
        mpk225::VoicedChord v{};
        if(chord&&mpk225::VoicingPlanner::planStyled(chord->root,chord->type,chord->bass,
                                                  c.style,t,previous,low,high,v)){
            previous=v;return v;
        }
        previous={};v={};v.count=1;v.notes[0]=t;return v;
    }
    mpk225::VoicedChord voice(const SmartConfig& c,uint8_t key,mpk225::VoicedChord& previous)const noexcept {
        const auto target=Map::layoutKey(c.settings,c.layout,key);
        mpk225::ChordCandidate chord{};
        const unsigned choice=c.choices[Map::degreeOf(c.settings,target%12)];
        const bool selected=select(c.settings,target%12,chord,choice);
        return voiceSelected(c,target,selected?&chord:nullptr,previous);
    }
};
}
