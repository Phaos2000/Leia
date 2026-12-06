#pragma once
// Shared native indexed-pixel page. UI/controller state lives outside the
// document; the same geometry is used for painting and hit testing.
#include "SequenceDocument.h"
#include "ChordsGui.h"
namespace leia::seq {
enum class Page { Main, Sequence, Arrange };
enum class Action { None, Main, Sequence, Arrange, Detach, Play, Stop, Rewind,
    Previous, Next, PoolPrevious, PoolNext, New, Undo, Redo, SelectStep,
    Chord, Velocity, Span, Gate, ClearRest, InsertRest, RemoveStep, Mute,
    Pool, Block, Append, Independent, RemoveBlock, EditBlock, EditPool, Length, Loop, SelectSequence, Name, Duplicate, DeleteSequence, Bars, Meter, DefaultSpan, LoopEnabled, Clock, Tempo, Repeat, ArrangementLoop };
struct Hit {Action action=Action::None;size_t index=0;chordsgui::Rect area{};};
struct PageState {
    Page page=Page::Sequence;
    size_t stepPage=0,poolPage=0,blockPage=0;
    size_t selectedStep=0,selectedBlock=0;
    Id selectedPool=0;
    Id playingSequence=0,playingOccurrence=0;
    size_t playingStep=capacity;bool detached=false,running=false,waiting=false,midiClock=false,pending=false;unsigned clock=0,tempoMilli=120000;
};
inline size_t pages(size_t count,size_t perPage) noexcept{return std::max<size_t>(1,(count+perPage-1)/perPage);}
inline size_t visibleSteps(const Sequence& s,Tick total)noexcept{const Tick tail=s.length.end>total?(s.length.end-total)/s.defaultSpan+((s.length.end-total)%s.defaultSpan!=0):0;
    return s.steps.size()+size_t(std::min<Tick>(capacity-s.steps.size(),tail));
}
class SequencePage {
    using Rect=chordsgui::Rect;using Canvas=chordsgui::Canvas;
    struct Control {Hit hit;bool enabled=true;};
    std::array<Control,160> controls_{};size_t controlCount_=0,focus_=160;
    std::vector<Tick> onsets_;uint64_t cachedRevision_=0,arrangementRevision_=0;Id cachedId_=0;Tick arrangementDuration_=0;
    static int x(int col){return chordsgui::gM.margin+col*chordsgui::gM.colPitch;}
    static int y(int row){return chordsgui::gM.row0+row*chordsgui::gM.pitch;}
    static Rect cell(int col,int cols,int row,int rows=1){using namespace chordsgui;return {x(col),y(row),cols*gM.colPitch-gM.gap,rows*gM.pitch-gM.gap};}
    static int padX(){return chordsgui::gM.boxTextDx;}
    static int padY(){return std::max(2,chordsgui::gM.gap/2);}
    static void label(Canvas& c,Rect r,const std::string& s,uint8_t color=chordsgui::R_TEXT,bool centered=true,int scale=1){
        using namespace chordsgui;const int room=r.w-2*padX(),h=gM.fontH*scale;
        if(room<=0||h+2*padY()>r.h)return;
        bool ellipsis=false;const auto count=fittedGlyphCount(glyphs(s).size(),room,scale,ellipsis);const int w=glyphsW(count,scale);
        if(w>room)return;drawText(c,centered?r.x+(r.w-w)/2:r.x+padX(),r.y+(r.h-h)/2,s,color,room,scale);
    }
    void addHit(Rect r,Action a,size_t index,bool enabled=true){
        if(a!=Action::None&&controlCount_<controls_.size())controls_[controlCount_++]={{a,index,r},enabled};
    }
    void button(Canvas& c,Rect r,const std::string& s,Action a,size_t index=0,bool active=false,bool enabled=true){
        using namespace chordsgui;drawBevel(c,r,active,enabled);label(c,r,s,enabled?R_TEXT:R_TEXT_DIM);addHit(r,a,index,enabled);
    }
    static std::string position(Tick ticks,Meter meter){
        Tick beat=4*ppq/meter.denominator,bar=meter.bar();
        return std::to_string(ticks/bar+1)+"."+std::to_string((ticks%bar)/beat+1)+(ticks%beat?"."+std::to_string(ticks%beat):"");
    }
    static std::string span(Tick ticks){for(unsigned n:{1u,2u,4u,8u,16u,32u,64u}){if(ticks==4*ppq/n)return "1/"+std::to_string(n);if(ticks==6*ppq/n)return "3/"+std::to_string(2*n);}
        return std::to_string(ticks)+" T";}
    void cache(const Document& doc,const Sequence& s){
        if(cachedId_==s.id&&cachedRevision_==doc.revision())return;
        onsets_.clear();onsets_.reserve(s.steps.size()+1);Tick t=0;onsets_.push_back(0);
        for(const auto& step:s.steps){t+=step.span;onsets_.push_back(t);}cachedId_=s.id;cachedRevision_=doc.revision();
    }
    Tick onset(const Sequence& s,size_t i)const noexcept{
        if(i<onsets_.size())return onsets_[i];
        Tick n=i-s.steps.size(),last=onsets_.back();if(n>(std::numeric_limits<Tick>::max()-last)/s.defaultSpan)return std::numeric_limits<Tick>::max();
        return last+n*s.defaultSpan;
    }
    static void meter(Canvas& c,Rect r,unsigned v,unsigned max,bool vertical,bool dim){
        using namespace chordsgui;drawBevel(c,r,true,true);
        Rect a{r.x+padX(),r.y+padY(),r.w-2*padX(),r.h-2*padY()};if(a.w<=0||a.h<=0)return;
        const auto col=dim?R_TEXT_DIM:R_DISP_MID;c.fill(a,R_DISP_OFF);
        if(vertical){const int w=std::max(2,a.w/3),x0=a.x+(a.w-w)/2;const int h=a.h*int(v)/int(max);
            if(h){c.fill({x0,a.y+a.h-h,w,h},col);c.hline(x0,a.y+a.h-h,w,R_TEXT);}}
        else{const int w=a.w*int(v)/int(max);if(w){c.fill({a.x,a.y,w,a.h},col);c.vline(a.x+w-1,a.y,a.h,R_TEXT);}}
    }
    void rail(Canvas& c,const Sequence& s,size_t first,size_t count,int row,Range range,uint8_t color,Action action){
        using namespace chordsgui;Rect a=cell(1,8,row);drawBevel(c,a,true,true);addHit(a,action,first);
        const int center=a.y+a.h/2,d=std::max(1,padY());
        for(int i=0;i<8&&first+size_t(i)<count;++i){auto t=onset(s,first+i),end=onset(s,first+i+1);if(t>=end)continue;
            auto lo=std::max(t,range.start),hi=std::min(end,range.end);if(lo>=hi)continue;
            const int left=x(i+1)+padX(),width=gM.colW-2*padX()-1;
            const int x0=left+int((double(lo-t)/double(end-t))*width),x1=left+int((double(hi-t)/double(end-t))*width);
            c.hline(x0,center,x1-x0+1,color);
            if(hi==end&&hi<range.end&&i<7)c.hline(x1,center,x(i+2)+padX()-x1+1,color);
            if(lo==range.start)c.fill({x0,center-d,d+1,2*d+1},color);
            if(hi==range.end)c.fill({std::max(x0,x1-d),center-d,std::min(d+1,x1-x0+1),2*d+1},color);
        }
    }
    void clockControls(Canvas& c,const PageState& v,int row,int col){
        button(c,cell(col,2,row),v.clock?(v.midiClock?"MIDI CLOCK":"HOST"):"INTERNAL",Action::Clock);
        button(c,cell(col+2,2,row),std::to_string(v.tempoMilli/1000)+" BPM",Action::Tempo,0,false,v.clock==0);
    }
    void sequence(Canvas& c,const Document& doc,PageState& v){
        using namespace chordsgui;const auto& s=*doc.state().find(doc.state().edit);cache(doc,s);
        const auto authoredOrLength=visibleSteps(s,onsets_.back());
        const auto count=std::min(capacity,pages(authoredOrLength,16)*16),pageCount=pages(count,16);v.stepPage=std::min(v.stepPage,pageCount-1);
        const auto sNum=std::to_string(s.id);
        button(c,cell(0,2,1),"SEQ: "+sNum,Action::SelectSequence);
        button(c,cell(2,4,1),"NAME: "+s.name,Action::Name);
        button(c,cell(6,2,1),"NEW",Action::New);button(c,cell(8,1,1),"DUP",Action::Duplicate);button(c,cell(9,1,1),"DEL",Action::DeleteSequence);
        button(c,cell(10,1,1),"UNDO",Action::Undo);button(c,cell(11,1,1),"REDO",Action::Redo);
        button(c,cell(0,2,2),s.autoLength?"BARS: AUTO":s.barPreset?"BARS: "+std::to_string(s.barPreset):"BARS: CUSTOM",Action::Bars);
        button(c,cell(2,2,2),"METER: "+std::to_string(s.meter.beats)+"/"+std::to_string(s.meter.denominator),Action::Meter);button(c,cell(4,2,2),"STEP: "+span(s.defaultSpan),Action::DefaultSpan);clockControls(c,v,2,6);
        button(c,cell(0,4,3),"LENGTH: "+position(s.length.start,s.meter)+" - "+position(s.length.end,s.meter),Action::Length);
        button(c,cell(4,4,3),"LOOP: "+position(s.loop.start,s.meter)+" - "+position(s.loop.end,s.meter),Action::Loop);
        button(c,cell(8,1,3),"<",Action::Previous,0,false,v.stepPage>0);
        label(c,cell(9,2,3),"PAGE "+std::to_string(v.stepPage+1)+"/"+std::to_string(pageCount));
        button(c,cell(11,1,3),">",Action::Next,0,false,v.stepPage+1<pageCount);
        button(c,cell(0,2,4),s.loopOn?"LOOP: ON":"LOOP: OFF",Action::LoopEnabled,0,s.loopOn);if(v.pending)label(c,cell(2,6,4),"STRUCTURAL EDIT PENDING",R_ACCENT,false);label(c,cell(8,4,4),v.running?"PLAYING: SEQ "+std::to_string(v.playingSequence):v.waiting?"WAITING FOR CLOCK":"STOPPED",R_DISP_MID);
        for(int group=0;group<2;++group){
            const int row=5+group*10;const auto first=v.stepPage*16+group*8;
            label(c,cell(0,1,row),"LENGTH",R_TEXT_DIM,false);label(c,cell(0,1,row+1),"LOOP",R_TEXT_DIM,false);
            label(c,cell(0,1,row+2),"STEP",R_TEXT_DIM,false);label(c,cell(0,1,row+3),"POS",R_TEXT_DIM,false);label(c,cell(0,1,row+4),"CHORD",R_TEXT_DIM,false);
            label(c,cell(0,1,row+5,3),"VEL",R_TEXT_DIM,false);label(c,cell(0,1,row+8),"SPAN",R_TEXT_DIM,false);label(c,cell(0,1,row+9),"GATE",R_TEXT_DIM,false);
            rail(c,s,first,count,row,s.length,R_TEXT_DIM,Action::Length);
            rail(c,s,first,count,row+1,s.loop,R_ACCENT,Action::Loop);
            for(int i=0;i<8;++i){const size_t idx=first+i;if(idx>=count)continue;
                auto t=onset(s,idx);const bool out=t<s.length.start||t>=s.length.end,authored=idx<s.steps.size();
                const auto* step=authored?&s.steps[idx]:nullptr;const bool playing=v.running&&v.playingSequence==s.id&&v.playingStep==idx;
                const auto mark=std::to_string(idx+1)+(out?" OUT":step&&step->mute?" M":"");
                button(c,cell(i+1,1,row+2),mark,Action::SelectStep,idx,playing);
                label(c,cell(i+1,1,row+3),position(t,s.meter),R_TEXT_DIM);
                const auto chord=step?(step->chord.count?(step->chord.name[0]?std::string(step->chord.name.data()):std::to_string(step->chord.notes[0])):"REST"):"";
                auto box=cell(i+1,1,row+4);drawBevel(c,box,v.selectedStep==idx,true);label(c,box,chord,out?R_TEXT_DIM:R_TEXT);
                if(v.selectedStep==idx)c.frame(box,R_ACCENT);addHit(box,Action::Chord,idx);
                if(!step)continue;
                auto vel=cell(i+1,1,row+5,3),gate=cell(i+1,1,row+9);
                meter(c,vel,step->peak?step->peak:step->chord.peak(),127,true,out||step->mute||!step->chord.count);addHit(vel,Action::Velocity,idx,step->chord.count!=0);
                button(c,cell(i+1,1,row+8),span(step->span),Action::Span,idx);
                meter(c,gate,step->gate,100,false,out||step->mute||!step->chord.count);addHit(gate,Action::Gate,idx,step->chord.count!=0);
            }
        }
        if(v.selectedStep<s.steps.size()){
            auto& step=s.steps[v.selectedStep];auto index=v.selectedStep;
            label(c,cell(9,3,5),"STEP "+std::to_string(index+1),R_TEXT_DIM,false);
            label(c,cell(9,3,6),step.chord.count?step.chord.name.data():"REST");
            label(c,cell(9,3,7),"POS: "+position(onset(s,index),s.meter),R_TEXT_DIM,false);
            label(c,cell(9,3,8),"PEAK: "+std::to_string(step.peak?step.peak:step.chord.peak()));
            button(c,cell(9,3,11),"SPAN: "+span(step.span),Action::Span,index);
            label(c,cell(9,3,12),"GATE: "+std::to_string(step.gate)+"%");
            button(c,cell(9,3,13),step.mute?"MUTE: ON":"MUTE: OFF",Action::Mute,index,step.mute);
            button(c,cell(9,3,18),"CLEAR TO REST",Action::ClearRest,index,false,step.chord.count!=0);
            button(c,cell(9,3,19),"INSERT REST",Action::InsertRest,index,false,s.steps.size()<capacity);
            button(c,cell(9,3,20),"REMOVE STEP",Action::RemoveStep,index);
        }else if(v.selectedStep<count){
            const auto index=v.selectedStep;
            label(c,cell(9,3,5),"STEP "+std::to_string(index+1),R_TEXT_DIM,false);
            label(c,cell(9,3,6),"EMPTY");
            label(c,cell(9,3,7),"POS: "+position(onset(s,index),s.meter),R_TEXT_DIM,false);
            button(c,cell(9,3,19),"ADD TIMED REST",Action::InsertRest,index,false,s.steps.size()<capacity);
        }
        label(c,cell(0,12,25),"EDITING SEQ "+sNum+" / "+std::to_string(s.steps.size())+" AUTHORED STEPS",R_TEXT,false);
        label(c,cell(0,12,26),"HINT: DRAG TO MOVE; REST CONSUMES TIME",R_TEXT_DIM,false);
    }
    void arrangement(Canvas& c,const Document& doc,PageState& v){
        using namespace chordsgui;const auto& d=doc.state();auto p=pages(d.pool.size(),12),q=pages(d.arrangement.size()+1,12);v.poolPage=std::min(v.poolPage,p-1);v.blockPage=std::min(v.blockPage,q-1);
        label(c,cell(0,4,1),"SEQUENCE POOL",R_TEXT_DIM,false);button(c,cell(4,2,1),"NEW SEQ",Action::New);button(c,cell(6,2,1),"EDIT SEQ",Action::EditPool);
        label(c,cell(0,4,2),"POOL: "+std::to_string(d.pool.size())+" SEQUENCES",R_TEXT_DIM,false);
        button(c,cell(4,1,2),"<",Action::PoolPrevious,0,false,v.poolPage>0);label(c,cell(5,2,2),"PAGE "+std::to_string(v.poolPage+1)+"/"+std::to_string(p));button(c,cell(7,1,2),">",Action::PoolNext,0,false,v.poolPage+1<p);
        for(int j=0;j<12;++j){auto index=v.poolPage*12+j;if(index>=d.pool.size())break;auto& s=*d.pool[index];const int col=2*(j%6),r=3+3*(j/6);auto a=cell(col,2,r,3);
            drawBevel(c,a,s.id==v.selectedPool,true);label(c,cell(col,2,r),"SEQ "+std::to_string(s.id));label(c,cell(col,2,r+1),s.name);label(c,cell(col,2,r+2),std::to_string(s.steps.size())+" STEPS",R_TEXT_DIM);addHit(a,Action::Pool,index);}
        label(c,cell(0,4,9),"ARRANGEMENT",R_TEXT_DIM,false);button(c,cell(4,1,9),"<",Action::Previous,0,false,v.blockPage>0);label(c,cell(5,2,9),"PAGE "+std::to_string(v.blockPage+1)+"/"+std::to_string(q));button(c,cell(7,1,9),">",Action::Next,0,false,v.blockPage+1<q);
        for(int j=0;j<12;++j){auto index=v.blockPage*12+j;if(index>d.arrangement.size())break;const int col=2*(j%6),r=10+4*(j/6);auto a=cell(col,2,r,4);
            if(index==d.arrangement.size()){drawBevel(c,a,false,true);label(c,cell(col,2,r+1),"+ APPEND");addHit(a,Action::Append,index);continue;}
            const auto& o=d.arrangement[index];const auto& s=*d.find(o.sequence);drawBevel(c,a,index==v.selectedBlock,true);label(c,cell(col,2,r),"SEQ "+std::to_string(s.id),o.id==v.playingOccurrence?R_DISP_ON:R_TEXT);label(c,cell(col,2,r+1),s.name);label(c,cell(col,2,r+2),"REPEAT: "+std::to_string(o.repeats));addHit(a,Action::Block,index);}
        if(v.selectedBlock<d.arrangement.size()){
            label(c,cell(0,4,18),"SELECTED BLOCK: "+std::to_string(v.selectedBlock+1),R_TEXT_DIM,false);
            button(c,cell(0,4,19),"EDIT BLOCK SEQ",Action::EditBlock,v.selectedBlock);
            button(c,cell(4,4,19),"MAKE INDEPENDENT",Action::Independent,v.selectedBlock);button(c,cell(8,4,19),"REMOVE BLOCK",Action::RemoveBlock,v.selectedBlock);button(c,cell(0,4,20),"REPEAT: "+std::to_string(d.arrangement[v.selectedBlock].repeats),Action::Repeat,v.selectedBlock);}
        if(arrangementRevision_!=doc.revision()){d.duration(arrangementDuration_);arrangementRevision_=doc.revision();}label(c,cell(4,4,20),"TOTAL: "+std::to_string(arrangementDuration_)+" TICKS");button(c,cell(8,4,20),d.arrangementLoop?"LOOP ARR: ON":"LOOP ARR: OFF",Action::ArrangementLoop,0,d.arrangementLoop);clockControls(c,v,22,0);if(v.pending)label(c,cell(4,8,22),"STRUCTURAL EDIT PENDING",R_ACCENT,false);
        label(c,cell(0,12,26),"HINT: DROP SEQUENCE ON BLOCK TO REPLACE",R_TEXT_DIM,false);
    }
public:
    void render(Canvas& c,const Document& doc,PageState& state){
        using namespace chordsgui;controlCount_=0;c.fill({0,0,c.w,c.h},R_FACE);
        c.fill({0,0,c.w,gM.headH},R_HEAD);c.hline(0,gM.headH,c.w,R_LINE);drawIcon(c,gM.margin,gM.iconY,1,gM.titleIcon);
        label(c,{gM.titleX-padX(),0,x(10)-gM.titleX-gM.gap,gM.headH},state.page==Page::Arrange?"LEIA / ARRANGE":"LEIA / SEQ",R_HEAD_TEXT,false,gM.titleScale);
        button(c,{x(10),gM.titleBtnY,2*gM.colPitch-gM.gap,gM.ctlH},state.detached?"DOCK":"POP OUT",Action::Detach);
        button(c,cell(0,2,0),"MAIN",Action::Main);button(c,cell(2,2,0),"SEQ",Action::Sequence,0,state.page==Page::Sequence);button(c,cell(4,2,0),"ARRANGE",Action::Arrange,0,state.page==Page::Arrange);
        button(c,cell(6,2,0),state.page==Page::Arrange?"PLAY ARR":"PLAY SEQ",Action::Play,0,state.running,state.page!=Page::Arrange||!doc.state().arrangement.empty());
        button(c,cell(8,2,0),"STOP",Action::Stop);button(c,cell(10,2,0),"REWIND",Action::Rewind);
        if(state.page==Page::Arrange)arrangement(c,doc,state);else sequence(c,doc,state);
        if(focus_<controlCount_&&controls_[focus_].enabled)c.frame(controls_[focus_].hit.area,R_ACCENT);
    }
    void clearFocus(){focus_=controls_.size();}
    void focusNext(int direction){
        if(!controlCount_)return;size_t at=focus_<controlCount_?focus_:(direction>0?controlCount_-1:0);
        for(size_t i=0;i<controlCount_;++i){at=direction>0?(at+1)%controlCount_:(at+controlCount_-1)%controlCount_;if(controls_[at].enabled){focus_=at;return;}}
    }
    Hit focused()const{return focus_<controlCount_&&controls_[focus_].enabled?controls_[focus_].hit:Hit{};}
    Tick snappedRail(const Document& doc,const Hit& h,int px)const noexcept{
        const auto* s=doc.state().find(doc.state().edit);if(!s)return 0;
        const int pitch=chordsgui::gM.colPitch;
        int col=std::clamp((px-x(1)+pitch/2)/pitch,0,8);
        return onset(*s,std::min<size_t>(capacity,h.index+size_t(col)));
    }
    Hit hit(int x,int y)const noexcept{
        for(size_t i=0;i<controlCount_;++i){const auto& c=controls_[i];const auto a=c.hit.area;if(c.enabled&&x>=a.x&&y>=a.y&&x<a.x+a.w&&y<a.y+a.h)return c.hit;}return {};
    }
};
} // namespace leia::seq
