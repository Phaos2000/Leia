#pragma once
#include "SequencePageController.h"
#include "SequenceEditorClient.h"
#include "PopupMenuGui.h"
#include "Audition.h"
#include "MemoryEdits.h"
#include <charconv>
#include <string_view>
namespace leia::plugin {
class SequencePanel {
    using Action=seq::Action;using Request=seq::Request;using EditAction=seq::EditAction;
    using Rect=chordsgui::Rect;using Canvas=chordsgui::Canvas;
    SequenceEditorClient& client_;
    const MemoryMeta& meta_;
    std::function<bool(const AuditionCommand&)> audition_;
    std::function<void(bool)> detached_;
    std::function<void(const seq::Chord*)> localAudition_;
    bool localHeld_=false;
    seq::Id lastEdit_=0;
    seq::SequencePage render_;
    seq::SequencePageController controller_;
    chordsgui::PopupMenu menu_{};
    bool popup_=false,menuRelease_=false;
    std::vector<seq::EditCommand> choices_;
    uint64_t pickerRevision_=0,token_=0;
    size_t inputIndex_=0;seq::Id inputId_=0;
    Request input_=Request::None;
    std::string inputText_,notice_;
    int pressX_=0,pressY_=0,mainNav_=-1;
    Rect mainTarget_{};bool mainOverlay_=false;
    seq::Hit pressHit_{};
    static bool in(Rect r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
    static void button(Canvas& c,Rect r,const std::string& label,bool on=false){
        using namespace chordsgui;drawBevel(c,r,on,true);
        const int room=r.w-2*gM.boxTextDx;if(room<=0)return;
        bool ellipsis=false;const auto n=fittedGlyphCount(glyphs(label).size(),room,1,ellipsis);
        const int w=glyphsW(n,1);drawText(c,r.x+(r.w-w)/2,r.y+(r.h-gM.fontH)/2,label,R_TEXT,room);
    }
    static Rect nav(int i){using namespace chordsgui;return {gM.margin+(4+i)*gM.colPitch,gM.titleBtnY,gM.colW,gM.ctlH};}
    bool send(seq::EditCommand e){if(!client_.submit(e)){notice_="EDIT REJECTED - REFRESH";return false;}notice_.clear();return true;}
    bool transport(SequenceAction action,unsigned clock,unsigned tempo){
        if(!client_.transport)return false;
        SequenceCommand cmd{uint64_t(action),client_.document.state().edit,clock,tempo};
        if(!client_.transport(cmd)){notice_="TRANSPORT REQUEST REJECTED";return false;}return true;
    }
    void openMenu(const std::vector<std::string>& labels,std::vector<seq::EditCommand> edits,int current,Rect anchor){
        choices_=std::move(edits);pickerRevision_=client_.revision;
        menu_=chordsgui::PopupMenu::dropDown(labels,current,anchor,{0,0,chordsgui::gM.W,chordsgui::gM.H});popup_=true;
    }
    void choose(int index){
        if(index>=0&&size_t(index)<choices_.size()&&pickerRevision_==client_.revision)send(choices_[index]);
        if(index!=chordsgui::kPopNone)popup_=false;
    }
    void spanMenu(const seq::Sequence& s,size_t index,bool defaultValue,Rect anchor){
        std::vector<std::string> labels;std::vector<seq::EditCommand> edits;int current=-1;
        auto span=defaultValue?s.defaultSpan:s.steps[index].span;
        for(unsigned n:{1u,2u,4u,8u,16u,32u,64u})for(unsigned type=0;type<3;++type){
            seq::Tick ticks=type==0?4*seq::ppq/n:type==1?6*seq::ppq/n:8*seq::ppq/(3*n);
            if(ticks==span)current=int(labels.size());
            labels.push_back("1/"+std::to_string(n)+(type==1?" DOTTED":type==2?" TRIPLET":""));
            if(defaultValue)edits.push_back(seq::edit(EditAction::DefaultSpan,s.id,0,ticks));
            else {auto& t=s.steps[index];edits.push_back(seq::edit(EditAction::Timing,s.id,index,ticks,t.gate,t.peak,t.mute));}
        }
        openMenu(labels,std::move(edits),current,anchor);
    }
    void entry(Request req,seq::Id id,size_t index,std::string text){
        input_=req;inputId_=id;inputIndex_=index;inputText_=std::move(text);pickerRevision_=client_.revision;
    }
    static bool number(std::string_view s,uint64_t& n){
        if(s.empty())return false;auto r=std::from_chars(s.data(),s.data()+s.size(),n);return r.ec==std::errc{}&&r.ptr==s.data()+s.size();
    }
    void commitEntry(){
        if(pickerRevision_!=client_.revision){input_=Request::None;notice_="EDIT CHANGED - TRY AGAIN";return;}
        const auto* s=client_.document.state().find(inputId_);
        bool ok=false;uint64_t n=0;
        if(input_==Request::NamePicker&&s){auto cmd=seq::edit(EditAction::Rename,s->id);auto name=memoryName(inputText_);std::copy(name.begin(),name.end(),cmd.text.begin());ok=send(cmd);}
        else if(input_==Request::TempoPicker){if(number(inputText_,n)&&n>=1&&n<=1000)ok=transport(SequenceAction::SetTempo,0,unsigned(n)*1000);}
        else if(input_==Request::RepeatPicker){if(number(inputText_,n)&&n&&n<=UINT32_MAX)ok=send(seq::edit(EditAction::Repeats,inputId_,0,n));}
        else if(s&&(input_==Request::LengthPicker||input_==Request::LoopPicker)){
            auto at=inputText_.find(':');uint64_t a=0,b=0;
            if(at!=std::string::npos&&number(std::string_view(inputText_).substr(0,at),a)&&number(std::string_view(inputText_).substr(at+1),b))
                ok=send(seq::edit(input_==Request::LengthPicker?EditAction::Length:EditAction::Loop,s->id,0,a,b,0,s->loopOn));
        }
        if(ok){input_=Request::None;notice_.clear();}else notice_="INVALID VALUE - ENTER OR ESC";
    }
    void handle(Request req,size_t index,Rect anchor){
        auto& d=client_.document;const auto* s=d.state().find(d.state().edit);if(!s)return;
        switch(req){
            case Request::PlaySequence:transport(SequenceAction::PlaySequence,state.clock,state.tempoMilli);break;
            case Request::PlayArrangement:transport(SequenceAction::PlayArrangement,state.clock,state.tempoMilli);break;
            case Request::Stop:transport(SequenceAction::Stop,state.clock,state.tempoMilli);break;
            case Request::Rewind:transport(SequenceAction::Rewind,state.clock,state.tempoMilli);break;
            case Request::Detach:case Request::Dock:if(detached_)detached_(req==Request::Detach);break;
            case Request::SpanPicker:if(index<s->steps.size())spanMenu(*s,index,false,anchor);break;
            case Request::DefaultSpanPicker:spanMenu(*s,0,true,anchor);break;
            case Request::SequencePicker:{
                std::vector<std::string> labels;std::vector<seq::EditCommand> edits;int cur=-1;
                for(auto& q:d.state().pool){if(q->id==s->id)cur=int(labels.size());labels.push_back("SEQ "+std::to_string(q->id)+" "+q->name);edits.push_back(seq::edit(EditAction::Select,q->id));}
                openMenu(labels,std::move(edits),cur,anchor);break;
            }
            case Request::BarsPicker:{
                std::vector<std::string> labels{"AUTO LENGTH"};std::vector<seq::EditCommand> edits{seq::edit(EditAction::Automatic,s->id,0,0,0,0,1)};
                int cur=s->autoLength?0:-1;for(unsigned n:{1u,2u,4u,8u,16u,32u,64u}){if(s->barPreset==n&&!s->autoLength)cur=int(labels.size());labels.push_back(std::to_string(n)+" BARS");edits.push_back(seq::edit(EditAction::Bars,s->id,0,n));}
                openMenu(labels,std::move(edits),cur,anchor);break;
            }
            case Request::MeterPicker:{
                std::vector<std::string> labels;std::vector<seq::EditCommand> edits;int cur=-1;
                for(unsigned den:{2u,4u,8u,16u})for(unsigned n=1;n<=16;++n){if(s->meter.beats==n&&s->meter.denominator==den)cur=int(labels.size());labels.push_back(std::to_string(n)+"/"+std::to_string(den));edits.push_back(seq::edit(EditAction::Meter,s->id,0,n,den));}
                openMenu(labels,std::move(edits),cur,anchor);break;
            }
            case Request::DeletePicker:{
                auto refs=std::count_if(d.state().arrangement.begin(),d.state().arrangement.end(),[&](const auto& o){return o.sequence==s->id;});
                if(d.state().pool.size()==1){notice_="KEEP AT LEAST ONE SEQUENCE";break;}
                openMenu({refs?"DELETE AND REMOVE "+std::to_string(refs)+" REFERENCES":"DELETE SEQUENCE"},
                         {seq::edit(EditAction::DeleteSequence,s->id,0,0,0,0,refs!=0)},-1,anchor);break;
            }
            case Request::NamePicker:entry(req,s->id,0,s->name);break;
            case Request::LengthPicker:entry(req,s->id,0,std::to_string(s->length.start)+":"+std::to_string(s->length.end));break;
            case Request::LoopPicker:entry(req,s->id,0,std::to_string(s->loop.start)+":"+std::to_string(s->loop.end));break;
            case Request::ClockPicker:transport(SequenceAction::Stop,1-state.clock,state.tempoMilli);break;
            case Request::TempoPicker:entry(req,s->id,0,std::to_string(state.tempoMilli/1000));break;
            case Request::RepeatPicker:if(index<d.state().arrangement.size()){auto& o=d.state().arrangement[index];entry(req,o.id,index,std::to_string(o.repeats));}break;
            default:break;
        }
    }
    void stopAudition(){if(localHeld_&&localAudition_)localAudition_(nullptr);localHeld_=false;if(token_&&audition_)audition_({0,token_,0,0,{}});token_=0;}
    void startAudition(size_t index){
        const auto* s=client_.document.state().find(client_.document.state().edit);
        if(!s||index>=s->steps.size()||!s->steps[index].chord.count)return;
        const auto& chord=s->steps[index].chord;
        if(localAudition_){localAudition_(&chord);localHeld_=true;return;}
        if(!meta_.revision||!audition_)return;
        // Wire capture is sorted; authored chord retains exact original order.
        auto sorted=chord;
        for(unsigned i=0;i<sorted.count;++i)for(unsigned j=i+1;j<sorted.count;++j)if(sorted.notes[j]<sorted.notes[i]){
            std::swap(sorted.notes[j],sorted.notes[i]);std::swap(sorted.velocities[j],sorted.velocities[i]);}
        static std::atomic<uint64_t> serial{1};const auto token=(uint64_t(1)<<62)|serial.fetch_add(1);
        auto capture=Capture::make(0,0,0,127,127,0,5,sorted.notes.data(),sorted.velocities.data(),sorted.count,sorted.name.data());
        if(capture.valid()&&audition_({meta_.revision,token,0,1,capture}))token_=token;
    }
public:
    seq::PageState state{};
    SequencePanel(SequenceEditorClient& c,const MemoryMeta& m,std::function<bool(const AuditionCommand&)> audition,std::function<void(bool)> detach)
        :client_(c),meta_(m),audition_(std::move(audition)),detached_(std::move(detach)){state.page=seq::Page::Main;}
    void localAudition(std::function<void(const seq::Chord*)> f){localAudition_=std::move(f);}
    ~SequencePanel(){stopAudition();}
    bool active()const{return state.page!=seq::Page::Main;}
    void sync(){
        auto& s=client_.status;state.running=s.state==2;state.waiting=s.state==1;state.pending=s.pending!=0;state.playingSequence=s.sequence;
        state.playingOccurrence=s.occurrence;state.playingStep=size_t(s.step);state.clock=unsigned(s.clock);state.tempoMilli=unsigned(s.tempoMilli);
        if(lastEdit_!=client_.document.state().edit||!state.selectedPool||!client_.document.state().find(state.selectedPool))state.selectedPool=client_.document.state().edit;lastEdit_=client_.document.state().edit;
    }
    bool mainOverlay()const{return mainOverlay_;}
    bool mainPress(int x,int y){
        mainNav_=-1;
        if(mainOverlay_){press(x,y);return true;}
        if(!state.detached&&client_.revision&&in(mainTarget_,x,y)){mainNav_=2;return true;}
        for(int i=0;i<2;++i)if(in(nav(i),x,y)){mainNav_=i;return true;}return false;
    }
    bool mainRelease(int x,int y){
        if(mainOverlay_){release(x,y);mainOverlay_=popup_||menuRelease_;return true;}
        if(mainNav_<0)return false;auto i=mainNav_;mainNav_=-1;
        if(i==2){if(in(mainTarget_,x,y)){handle(Request::SequencePicker,0,mainTarget_);mainOverlay_=popup_;}return true;}
        if(in(nav(i),x,y)){state.page=i==0?seq::Page::Sequence:seq::Page::Arrange;if(client_.poll)client_.poll();}
        return true;
    }
    void drawMain(Canvas& c,const chordsgui::View& view){
        using namespace chordsgui;
        button(c,nav(0),"SEQ");button(c,nav(1),"ARRANGE");
        if(client_.revision&&!state.detached){
            const auto header=layout(view).r[C_SKETCH];
            mainTarget_={header.x,header.y,2*gM.colPitch-gM.gap,header.h};
            c.fill(header,R_FACE);button(c,mainTarget_,"SEQ "+std::to_string(client_.document.state().edit));
            Control summary{};summary.id=C_SKETCH;summary.r={header.x+2*gM.colPitch,header.y,header.w-2*gM.colPitch,header.h};summary.label=view.memState;drawControl(c,summary,view);
        }
        if(client_.revision){Control ctl{};ctl.id=C_STORE;ctl.kind=Kind::Button;ctl.r=layout(view).r[C_STORE];ctl.visible=true;ctl.enabled=view.memCanStore;ctl.label="ADD TO SEQ "+std::to_string(client_.document.state().edit);drawControl(c,ctl,view);}
        if(mainOverlay_&&popup_)drawPopup(c,menu_.p);
    }
    void render(Canvas& c){
        using namespace chordsgui;sync();if(c.w!=gM.W||c.h!=gM.H)c=Canvas(gM.W,gM.H);
        render_.render(c,client_.document,state);
        if(!notice_.empty())button(c,{gM.margin,gM.row0+25*gM.pitch,gM.contentW,gM.ctlH},notice_);
        if(popup_)drawPopup(c,menu_.p);
        if(input_!=Request::None){
            Rect a{gM.margin+gM.colPitch,gM.row0+21*gM.pitch,10*gM.colPitch-gM.gap,3*gM.pitch};
            c.fill(a,R_FACE);c.frame(a,R_ACCENT);
            const std::string hint=input_==Request::LengthPicker||input_==Request::LoopPicker?"START:END (TICKS) - ENTER TO APPLY":input_==Request::NamePicker?"SEQUENCE NAME - ENTER TO APPLY":input_==Request::TempoPicker?"TEMPO BPM - ENTER TO APPLY":"REPEAT COUNT - ENTER TO APPLY";
            button(c,{a.x+gM.gap,a.y+gM.gap,a.w-2*gM.gap,gM.ctlH},hint);
            button(c,{a.x+gM.gap,a.y+gM.pitch+gM.gap,a.w-2*gM.gap,gM.ctlH},inputText_+" |",true);
            button(c,{a.x+gM.gap,a.y+2*gM.pitch+gM.gap,4*gM.colPitch-gM.gap,gM.ctlH},"BACKSPACE / ESC TO CANCEL");
        }
    }
    void press(int x,int y){
        render_.clearFocus();stopAudition();pressX_=x;pressY_=y;
        if(input_!=Request::None)return;
        if(popup_){if(!menu_.p.inside(x,y)){popup_=false;menuRelease_=true;}else menu_.barPress(x,y);return;}
        pressHit_=render_.hit(x,y);controller_.press(client_.document,render_,x,y);
        if(pressHit_.action==Action::Chord)startAudition(pressHit_.index);
    }
    void move(int x,int y){
        if(popup_){if(menu_.bar.held())menu_.barMove(x,y);else menu_.hover(x,y);return;}
        if(std::abs(x-pressX_)>=chordsgui::gM.gap||std::abs(y-pressY_)>=chordsgui::gM.gap)stopAudition();
    }
    void release(int x,int y){
        stopAudition();if(input_!=Request::None)return;
        if(menuRelease_){menuRelease_=false;return;}
        if(popup_){if(menu_.bar.held())menu_.barRelease(x,y);else choose(menu_.click(x,y));return;}
        auto result=controller_.release(client_.document,state,render_,x,y,[&](const seq::EditCommand& cmd){return send(cmd);});
        if(state.detached&&state.page==seq::Page::Main){state.page=seq::Page::Sequence;if(detached_)detached_(false);return;}
        handle(result.request,result.index,pressHit_.area);
    }
    bool externalDrop(const seq::Chord& chord,uint64_t revision,int x,int y,bool replace){
        if(state.page!=seq::Page::Sequence||popup_||input_!=Request::None||revision!=client_.revision){notice_="DROP CANCELLED - TARGET CHANGED";return false;}
        seq::EditCommand cmd{};
        if(!seq::SequencePageController::externalCommand(client_.document,render_,chord,x,y,replace,cmd)){notice_="DROP ON REST / EMPTY / EDGE; SHIFT REPLACES";return false;}
        if(!send(cmd))return false;state.selectedStep=size_t(cmd.index);return true;
    }
    void wheel(int delta){if(popup_)menu_.wheel(delta);else if(state.page==seq::Page::Sequence){if(delta<0)++state.stepPage;else if(state.stepPage)--state.stepPage;}else{if(delta<0)++state.blockPage;else if(state.blockPage)--state.blockPage;}}
    bool key(chordsgui::PopKey key,int character,bool ctrl,bool repeat){
        using namespace chordsgui;
        if(input_!=Request::None){
            if(key==PK_ESC){input_=Request::None;return true;}
            if(key==PK_ENTER){commitEntry();return true;}
            if(character==8){if(!inputText_.empty())inputText_.pop_back();return true;}
            if(character>=32&&character<127&&inputText_.size()<(input_==Request::NamePicker?24:48)){inputText_.push_back(char(character));return true;}
            return true;
        }
        if(popup_){if(key==PK_ESC)popup_=false;else choose(menu_.key(key));if(!popup_)mainOverlay_=false;return true;}
        if(key==PK_ESC){cancel();return true;}
        if(!repeat&&ctrl&&(character=='z'||character=='Z'||character=='y'||character=='Y')){send(seq::edit(character=='z'||character=='Z'?EditAction::Undo:EditAction::Redo));return true;}
        if(key==PK_PGUP||key==PK_PGDN){wheel(key==PK_PGUP?1:-1);return true;}
        if(character==9||key==PK_LEFT||key==PK_RIGHT||key==PK_UP||key==PK_DOWN){render_.focusNext(key==PK_LEFT||key==PK_UP?-1:1);return true;}
        if(key==PK_ENTER){auto h=render_.focused();if(h.action!=Action::None){
            if(h.action==Action::Velocity||h.action==Action::Gate)return true;
            const int x=h.area.x+h.area.w/2,y=h.area.y+h.area.h/2;pressHit_=h;controller_.press(client_.document,render_,x,y);release(x,y);return true;}}
        return false;
    }
    void cancel(){stopAudition();render_.clearFocus();controller_.cancel();popup_=menuRelease_=mainOverlay_=false;input_=Request::None;mainNav_=-1;}
    void renew(){if(token_&&audition_)audition_({0,token_,0,2,{}});}
};
}
