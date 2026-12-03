#include "SmartDefaults.h"
#include "ConfigBank.h"
#include "NoteRouter.h"
#include "PcChordRouter.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <chrono>
using namespace mpk225;
using namespace leia::plugin;
static void ck(bool v,int line){if(!v){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
int main(){
    auto t0=std::chrono::steady_clock::now();
    const auto& table=SmartDefaults::prepare();
    auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-t0).count();
    unsigned n=0;
    SmartChordMap map;
    for(unsigned s=0;s<static_cast<unsigned>(ScaleMode::Count);++s)
    for(unsigned c=0;c<static_cast<unsigned>(ChordColour::Count);++c)
    for(unsigned r=0;r<static_cast<unsigned>(ChordRange::Count);++r)
    for(unsigned lead=0;lead<=kMaxLeadTarget;++lead)
    for(unsigned t=0;t<12;++t){
        SmartChordSettings settings{static_cast<uint8_t>(t),static_cast<ScaleMode>(s),
                                    static_cast<ChordColour>(c),static_cast<ChordRange>(r),lead?static_cast<uint8_t>(lead-1):kNoLeadTarget};
        CHECK(map.setSettings(settings));
        for(unsigned k=0;k<12;++k){
            SmartChordMap::Selection expected{};
            ChordCandidate got{};
            bool ok=map.select(static_cast<uint8_t>(k),expected);
            bool actual=table.select(settings,static_cast<uint8_t>(k),got);
            if(ok!=actual||(ok&&(got.root!=expected.chord.root||got.bass!=expected.chord.bass||got.type!=expected.chord.type||got.tag!=expected.chord.tag))){
                std::fprintf(stderr,"Mismatch scale %u colour %u range %u tonic %u key %u\n",s,c,r,t,k);
                return 1;
            }
            // Check a real candidate (including slash/lead chords), then an
            // arbitrary possibly unavailable choice; compare the fallback too.
            const auto candidate=map.list()[map.listSize()-1];
            const unsigned code=1+12*static_cast<unsigned>(candidate.type)+(candidate.root+12u-candidate.bass)%12u;
            for(unsigned pick:{code,1+(s*17+c*13+r*7+lead*19+t*23+k*31)%choiceMax}){
                const auto degree=SmartChordMap::degreeOf(settings,static_cast<uint8_t>(k));
                StoredChordChoice stored{true,static_cast<ChordType>((pick-1)/12),static_cast<uint8_t>((pick-1)%12)};
                CHECK(map.setChoice(degree,stored));
                CHECK(map.select(static_cast<uint8_t>(k),expected));
                bool missing=false;
                CHECK(table.select(settings,static_cast<uint8_t>(k),got,pick,&missing));
                CHECK(got.root==expected.chord.root&&got.bass==expected.chord.bass&&got.type==expected.chord.type&&got.tag==expected.chord.tag&&missing==expected.choiceMissing);
                CHECK(map.setChoice(degree,{}));
            }
            ++n;
        }
    }
    std::printf("PASS: %u SMART default mappings, %lld ms one-time table construction\n",n,static_cast<long long>(ms));
    // Verify EVERY offered membership bit and tag for canonical C contexts,
    // plus the fallback for every unavailable code. Differing defaults remain
    // context-specific even when the immutable candidate payload is shared.
    unsigned long long choicesChecked=0;
    for(unsigned scale=0;scale<unsigned(ScaleMode::Count);++scale)
    for(unsigned colour=0;colour<unsigned(ChordColour::Count);++colour)
    for(unsigned range=0;range<unsigned(ChordRange::Count);++range)
    for(unsigned lead=0;lead<=kMaxLeadTarget;++lead){
        SmartChordSettings s{0,static_cast<ScaleMode>(scale),static_cast<ChordColour>(colour),
                             static_cast<ChordRange>(range),lead?static_cast<uint8_t>(lead-1):kNoLeadTarget};
        for(unsigned key=0;key<12;++key){
            const auto bass=SmartChordMap::effectiveKey(s,static_cast<uint8_t>(key));
            ChordCandidate list[SmartChordMap::kMaxCandidates]{};
            const auto count=SmartChordMap::build(s,bass,list,SmartChordMap::kMaxCandidates);
            CHECK(count!=0);
            const auto defaultIndex=SmartChordMap::defaultIndex(s,bass,list,count);
            std::array<int,choiceMax+1> byCode;byCode.fill(-1);
            for(size_t i=0;i<count;++i){
                const auto code=1+12*unsigned(list[i].type)+(list[i].root+12u-list[i].bass)%12u;
                if(byCode[code]<0)byCode[code]=static_cast<int>(i);
            }
            for(unsigned code=0;code<=choiceMax;++code){
                const int selected=byCode[code];
                const auto& expected=list[selected<0?defaultIndex:static_cast<size_t>(selected)];
                ChordCandidate got{};bool missing=false;
                CHECK(table.select(s,static_cast<uint8_t>(key),got,code,&missing));
                CHECK(got.root==expected.root&&got.bass==expected.bass&&got.type==expected.type&&
                      got.tag==expected.tag&&missing==(code!=0&&selected<0));
                ++choicesChecked;
            }
        }
    }
    std::printf("PASS: %llu exhaustive canonical membership/tag/fallback comparisons\n",choicesChecked);
    // Compare the real standalone router to the plugin at the message level.
    // Fresh router per setting; monophonic inputs exercise exact voicing and
    // voice-leading history, and leave neither router with held notes.
    // A restore racing an old audio snapshot must win, including when the
    // restored value matches the old value (ABA). No stale choice commits.
    ConfigBank bank(7);
    auto before=bank.begin();CHECK(before.valid);
    MusicalState a=before.state;a.choices[0]=1;a.config=99;
    bank.restore(before.state);bank.publish(before,a);
    MusicalState gotState{};CHECK(bank.read(gotState)&&gotState.config==7&&gotState.choices[0]==0);
    auto fresh=bank.begin();bank.publish(fresh,a);
    CHECK(bank.read(gotState)&&gotState.config==99&&gotState.choices[0]==1);
    std::printf("PASS: tagged state publication and stale-restore rejection\n");
    unsigned steps=0;
    for(unsigned s=0;s<static_cast<unsigned>(ScaleMode::Count);++s)
    for(unsigned style=0;style<static_cast<unsigned>(VoicingStyle::Count);++style)
    for(unsigned layout=0;layout<2;++layout)
    for(unsigned bassMode=0;bassMode<3;++bassMode){
        ChordRouter standalone;
        applyAppDefaults(standalone);
        SmartConfig config{};
        config.smart=true;
        config.settings.scale=static_cast<ScaleMode>(s);
        config.settings.tonic=static_cast<uint8_t>((s+style)%12);
        config.settings.colour=static_cast<ChordColour>((s+layout)%4);
        config.settings.range=static_cast<ChordRange>((style+layout)%3);
        config.style=static_cast<VoicingStyle>(style);
        config.layout=static_cast<KeyLayout>(layout);
        config.settings.target=static_cast<uint8_t>((s+style+layout)%kMaxLeadTarget);
        CHECK(standalone.map.setSettings(config.settings));
        for(unsigned k=0;k<12;++k){
            const unsigned code=1+(s*23+style*97+layout*13+k*31)%choiceMax;
            config.choices[k]=static_cast<uint16_t>(code);
            CHECK(standalone.map.setChoice(static_cast<uint8_t>(k),{true,static_cast<ChordType>((code-1)/12),static_cast<uint8_t>((code-1)%12)}));
        }
        standalone.style=config.style;
        standalone.layout=config.layout;
        NoteRouter plugin;
        plugin.setSmartConfig(config);
        std::vector<uint32_t> a,b;
        auto oldOut=[&](uint32_t raw){a.push_back(raw);};
        auto newOut=[&](NoteRouter::Output e){b.push_back(pack(static_cast<uint8_t>((e.on?0x90:0x80)|e.channel),e.pitch,e.velocity));};
        standalone.bassNote=bassMode!=0;
        standalone.bassChannel=bassMode==2?1:16;
        Performance perf{};perf.bass=standalone.bassNote;perf.bassChannel=standalone.bassChannel;
        plugin.setPerformance(perf,0,newOut);
        for(int key:{60,65,67,61,59,72,0,127,64,62,48,70}){
            a.clear();b.clear();
            standalone.consume(pack(0x90,static_cast<uint8_t>(key),100),0,oldOut);
            CHECK(plugin.noteOn(0,key,100,key,0,newOut));
            if(a!=b){std::fprintf(stderr,"Standalone differential: scale %u style %u layout %u bass %u key %d, %zu vs %zu\n",s,style,layout,bassMode,key,a.size(),b.size());for(auto x:a)std::fprintf(stderr,"old %06x\n",x);for(auto x:b)std::fprintf(stderr,"new %06x\n",x);return 1;}
            a.clear();b.clear();
            standalone.consume(pack(0x80,static_cast<uint8_t>(key),0),0,oldOut);
            CHECK(plugin.noteOff(0,key,key,0,newOut));CHECK(a==b);
            ++steps;
        }
    }
    std::printf("PASS: %u SMART chord presses and releases match standalone, all scales, voicings, layouts and bass routes\n",steps);
    unsigned freeChecks=0;
    for(unsigned type=0;type<static_cast<unsigned>(ChordType::Count);++type)
    for(unsigned style=0;style<static_cast<unsigned>(VoicingStyle::Count);++style)
    for(unsigned layout=0;layout<2;++layout)
    for(unsigned snap=0;snap<2;++snap)
    for(unsigned bass=0;bass<3;++bass){
        ChordRouter standalone;
        applyAppDefaults(standalone);
        standalone.mode=ChordPlayMode::Free;
        const auto chord=static_cast<ChordType>(type);
        standalone.family=ChordFamilies::familyOf(chord);
        standalone.shape=ChordFamilies::indexInFamily(chord);
        SmartConfig config{};
        config.settings.tonic=static_cast<uint8_t>((style+type)%12);
        config.settings.scale=static_cast<ScaleMode>((type+style+layout)%static_cast<unsigned>(ScaleMode::Count));
        config.style=static_cast<VoicingStyle>(style);
        config.layout=static_cast<KeyLayout>(layout);
        CHECK(standalone.map.setSettings(config.settings));
        standalone.style=config.style;standalone.layout=config.layout;
        standalone.snap=snap!=0;standalone.bassNote=bass!=0;standalone.bassChannel=bass==2?1:16;
        NoteRouter plugin;
        plugin.setSmartConfig(config);plugin.setChord(chord);plugin.setFreeVoicing(true,snap!=0);
        std::vector<uint32_t> a,b;
        auto oldOut=[&](uint32_t raw){a.push_back(raw);};
        auto newOut=[&](NoteRouter::Output e){b.push_back(pack(static_cast<uint8_t>((e.on?0x90:0x80)|e.channel),e.pitch,e.velocity));};
        Performance perf{};perf.bass=bass!=0;perf.bassChannel=standalone.bassChannel;
        plugin.setPerformance(perf,0,newOut);
        for(int key:{60,65,67,61,59,72,0,127,64,62,48,70}){
            a.clear();b.clear();
            standalone.consume(pack(0x90,static_cast<uint8_t>(key),100),0,oldOut);
            CHECK(plugin.noteOn(0,key,100,key,0,newOut));
            if(a!=b){
                std::fprintf(stderr,"FREE mismatch shape %u style %u layout %u snap %u bass %u key %d\n",type,style,layout,snap,bass,key);
                for(auto x:a)std::fprintf(stderr,"old %06x\n",x);for(auto x:b)std::fprintf(stderr,"new %06x\n",x);return 1;
            }
            a.clear();b.clear();
            standalone.consume(pack(0x80,static_cast<uint8_t>(key),0),0,oldOut);
            CHECK(plugin.noteOff(0,key,key,0,newOut));CHECK(a==b);
            ++freeChecks;
        }
    }
    std::printf("PASS: %u FREE chord presses and releases match standalone, all shapes, voicings, layouts, snap and bass routes\n",freeChecks);
}
