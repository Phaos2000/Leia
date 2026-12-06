#include "IndexedPaintCopy.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace chordsgui;
static void check(bool b,int line){if(!b){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) check((x),__LINE__)
static bool sameRow(const Row& a,const Row& b){
    return a.header==b.header&&a.name==b.name&&a.numeral==b.numeral&&a.purpose==b.purpose&&
        a.tag==b.tag&&a.value==b.value&&a.current==b.current&&a.tones==b.tones&&a.isDefault==b.isDefault;
}
int main(){
    // Vector renderer oracle: clipping, UTF-8, exact-capacity/fallback and colon spacing.
    for(int m=0;m<kMetricsCount;++m){
        useMetrics(m);
        for(const std::string& s: {std::string(""),std::string("ABCDxyz"),std::string("A\xE2\x99\xAF B\xE2\x99\xAD"),std::string(256,'W'),std::string(260,'W')}){
            const auto all=glyphs(s);
            CHECK(labelW(s)==glyphsW(all.size())-spareColumn(all));
            Canvas a(200,20),b(200,20);
            CHECK(drawTextColon(a,0,0,s,R_TEXT)==drawText(b,0,0,s+":",R_TEXT));
            CHECK(a.px==b.px);
            for(int w=0;w<100;++w){
                Canvas actual(140,40),expected(140,40);
                const auto g=fitGlyphs(all,w);
                CHECK(drawText(actual,0,0,s,R_TEXT,w)==glyphsW(g.size()));
                for(size_t i=0;i<g.size();++i)drawGlyph(expected,int(i)*kFontAdvance,0,g[i],R_TEXT);
                const auto cg=fitGlyphs(all,w-gM.centrePad);
                const int x=(w-(glyphsW(cg.size())-spareColumn(cg)))/2;
                CHECK(drawCentred(actual,Rect{0,20,w,20},20,s,R_TEXT)==x);
                for(size_t i=0;i<cg.size();++i)drawGlyph(expected,x+int(i)*kFontAdvance,20,cg[i],R_TEXT);
                CHECK(actual.px==expected.px);
            }
        }
    }
    // Independent clipped pixel oracle, every font glyph and boundary, including scaled fallback.
    for(int m=0;m<kMetricsCount;++m){
        useMetrics(m);
        const auto& f=*gM.font;
        for(int ch=kFontFirst-1;ch<=kFontLast+1;++ch)
            for(int scale=1;scale<=3;++scale)
                for(int x:{-2,0,3,20-f.w,19,22})
                    for(int y:{-2,0,3,20-f.h,19,22}){
                        Canvas actual(20,20),expected(20,20);
                        drawGlyph(actual,x,y,ch,R_TEXT,scale);
                        const int code=ch<kFontFirst||ch>kFontLast?'?':ch;
                        const uint8_t* rows=f.rows+(code-kFontFirst)*f.h;
                        for(int r=0;r<f.h;++r)for(int bit=0;bit<f.w;++bit)
                            if(rows[r]&((1<<(f.w-1))>>bit))
                                expected.fill(Rect{x+bit*scale,y+r*scale,scale,scale},R_TEXT);
                        CHECK(actual.px==expected.px);
                    }
    }
    {
        Canvas source(29,23);
        uint32_t random=8126;
        auto next=[&](){random=random*1664525u+1013904223u;return random;};
        for(auto& p:source.px)p=static_cast<uint8_t>(next()%kPaletteCount);
        std::vector<uint8_t> actual,reference;
        std::vector<int> columns;
        for(int k=1;k<=4;++k)for(int i=0;i<3000;++i){
            const int W=source.w*k,H=source.h*k;
            const int x=int(next()%W),y=int(next()%H);
            const int w=1+int(next()%(W-x)),h=1+int(next()%(H-y)),stride=(w+3)&~3;
            reference.assign(static_cast<size_t>(stride)*h,0);
            for(int row=0;row<h;++row)for(int col=0;col<w;++col)
                reference[static_cast<size_t>(row)*stride+col]=source.at((x+col)/k,(y+row)/k);
            copyIndexedPaintRect(source,k,x,y,w,h,actual,columns);
            CHECK(actual==reference);
        }
    }
    useMetrics(0);

    ChordRouter r;KnobLearn knob;View cached;
    auto compare=[&](int key){
        fillFromRouter(cached,r,key,knob);
        std::array<ChordCandidate,SmartChordMap::kMaxCandidates> last{};
        const auto n=r.map.listSize();std::copy_n(r.map.list(),n,last.begin());
        View fresh;fillFromRouter(fresh,r,key,knob);
        for(unsigned i=0;i<12;++i)CHECK(cached.tiles[i]==fresh.tiles[i]);
        CHECK(cached.listTitle==fresh.listTitle&&cached.rows.size()==fresh.rows.size());
        for(size_t i=0;i<cached.rows.size();++i)CHECK(sameRow(cached.rows[i],fresh.rows[i]));
        CHECK(r.map.listSize()==n);
        for(size_t i=0;i<n;++i){
            const auto& a=last[i];const auto& b=r.map.list()[i];
            CHECK(a.root==b.root&&a.bass==b.bass&&a.type==b.type&&a.kind==b.kind&&a.tag==b.tag&&a.mask==b.mask);
        }
    };
    for(unsigned mode=0;mode<4;++mode){
        r.mode=static_cast<ChordPlayMode>(mode);
        for(unsigned scale=0;scale<unsigned(ScaleMode::Count);++scale){
            SmartChordSettings s{};s.scale=static_cast<ScaleMode>(scale);s.tonic=scale%12;
            CHECK(r.map.setSettings(s));
            for(int k=0;k<12;++k){compare(k);compare(k);}
            r.bypass=!r.bypass;compare(0);compare(0);
            r.snap=!r.snap;compare(1);
            s.colour=static_cast<ChordColour>((scale+1)%unsigned(ChordColour::Count));
            s.range=static_cast<ChordRange>((scale+1)%unsigned(ChordRange::Count));
            s.target=0;
            CHECK(r.map.setSettings(s));compare(2);compare(2);
            r.family=static_cast<ChordFamily>((scale+1)%unsigned(ChordFamily::Count));
            r.shape=0;compare(3);compare(3);
            if(ChordFamilies::size(r.family)>1){r.shape=1;compare(3);}
            StoredChordChoice c{};c.custom=true;c.type=ChordType::Minor;
            CHECK(r.map.setChoice(1,c));compare(1);compare(1);
            r.map.resetAll();compare(1);
        }
    }
    std::puts("PASS: cached and fresh harmony views, list side effects, scale/tonic/mode/bypass/snap/choice invalidation");
    // Same workload, same code, with and without cache hits.
    if(!std::getenv("LEIA_GUI_CACHE_BENCH"))return 0;
    r=ChordRouter{};r.mode=ChordPlayMode::Smart;
    auto measure=[&](bool forceFresh){
        View v;
        constexpr int count=12000;
        size_t checksum=0;
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<count;++i){
            if(forceFresh)v.harmonyKeyValid=false;
            fillFromRouter(v,r,(i/2)%12,knob);
            checksum+=v.rows.size()+v.tiles[0].chord.size();
        }
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::printf("%s %.2f ms / %d refreshes, checksum %zu\n",forceFresh?"uncached":"cached",ms,count,checksum);
        return checksum;
    };
    for(int repeat=0;repeat<3;++repeat){const auto before=measure(true);CHECK(measure(false)==before);}
}