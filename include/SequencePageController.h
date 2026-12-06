#pragma once
#include "SequencePage.h"
#include "SequenceEdit.h"
namespace leia::seq {
// A gesture is a single transaction. Never commit against a changed revision.
// The host owns actual audition, transport, window lifecycle, and edit dialogs.
enum class Request { None, PlaySequence, PlayArrangement, Stop, Rewind, Detach, Dock, Audition, SpanPicker, LengthPicker, LoopPicker, SequencePicker, NamePicker, DeletePicker, BarsPicker, MeterPicker, DefaultSpanPicker, ClockPicker, TempoPicker, RepeatPicker };
struct EditResult {bool changed=false;Request request=Request::None;size_t index=0;};
class SequencePageController {
    struct Gesture {Hit source{};uint64_t revision=0;Id sequence=0;int x=0,y=0;bool active=false;} drag_;
    static bool same(const Hit& a,const Hit& b){return a.action==b.action&&a.index==b.index;}
    static bool chordAction(Action a){return a==Action::Chord||a==Action::SelectStep;}
    static bool isDrag(Action a){return chordAction(a)||a==Action::Pool||a==Action::Block||a==Action::Velocity||a==Action::Gate;}
    static int percent(int amount,int size,int max){return size>1?std::clamp((std::clamp(amount,0,size-1)*max+(size-1)/2)/(size-1),0,max):max;}
public:
    void cancel()noexcept{drag_={};}
    void press(const Document& d,const SequencePage& page,int x,int y){
        drag_={page.hit(x,y),d.revision(),d.state().edit,x,y,true};
    }
    template<class Execute>
    EditResult release(Document& d,PageState& v,const SequencePage& page,int x,int y,Execute&& execute){
        auto apply=[&](EditCommand cmd){cmd.revision=d.revision();return execute(cmd);};
        const auto g=drag_;cancel();if(!g.active||g.revision!=d.revision()||g.sequence!=d.state().edit)return {};
        const auto dest=page.hit(x,y);const auto a=g.source.action;const auto idx=g.source.index;
        const auto& state=d.state();const auto* s=state.find(state.edit);
        if(!s)return {};
        const bool moved=std::abs(x-g.x)>=chordsgui::gM.gap||std::abs(y-g.y)>=chordsgui::gM.gap;
        if(moved&&(a==Action::Length||a==Action::Loop)&&g.source.area.h<=chordsgui::gM.ctlH&&g.source.area.w>6*chordsgui::gM.colPitch){
            auto range=a==Action::Length?s->length:s->loop;const auto initial=page.snappedRail(d,g.source,g.x),end=page.snappedRail(d,g.source,x);
            const auto dist=[](Tick a,Tick b){return a>b?a-b:b-a;};
            if(dist(initial,range.start)<=dist(initial,range.end)){range.start=std::min(end,range.end-1);}
            else range.end=std::max(end,range.start+1);
            if(a==Action::Loop){range.start=std::clamp(range.start,s->length.start,s->length.end-1);range.end=std::clamp(range.end,range.start+1,s->length.end);}
            return {apply(edit(a==Action::Length?EditAction::Length:EditAction::Loop,s->id,0,range.start,range.end,0,s->loopOn))};
        }
        if(moved&&isDrag(a)){
            if(chordAction(a)&&chordAction(dest.action)&&idx<s->steps.size()&&dest.index<s->steps.size()){
                bool ok=apply(edit(EditAction::MoveStep,s->id,idx,dest.index));if(ok)v.selectedStep=dest.index;return {ok};
            }
            if(a==Action::Pool&&idx<state.pool.size()){
                Id id=state.pool[idx]->id;
                if(dest.action==Action::Pool){return {apply(edit(EditAction::MovePool,0,idx,dest.index))};}
                if(dest.action==Action::Append){return {bool(apply(edit(EditAction::InsertOccurrence,id,dest.index,1)))};}
                if(dest.action==Action::Block&&dest.index<state.arrangement.size()){
                    // The middle replaces; the visible leading/trailing edge inserts.
                    const int edge=std::max(3,dest.area.w/6),relative=x-dest.area.x;
                    if(relative<edge)return {bool(apply(edit(EditAction::InsertOccurrence,id,dest.index,1)))};
                    if(relative>=dest.area.w-edge)return {bool(apply(edit(EditAction::InsertOccurrence,id,dest.index+1,1)))};
                    return {apply(edit(EditAction::Retarget,state.arrangement[dest.index].id,0,id))};
                }
            }
            if(a==Action::Block&&dest.action==Action::Block)return {apply(edit(EditAction::MoveArrangement,0,idx,dest.index))};
        }
        if((a==Action::Velocity||a==Action::Gate)&&idx<s->steps.size()){
            const auto& step=s->steps[idx];const auto r=g.source.area;
            auto peak=step.peak,gate=step.gate;
            if(a==Action::Velocity)peak=uint8_t(std::max(1,percent(r.y+r.h-1-y,r.h,127)));
            else gate=uint8_t(percent(x-r.x,r.w,100));
            v.selectedStep=idx;return {apply(edit(EditAction::Timing,s->id,idx,step.span,gate,peak,step.mute))};
        }
        if(!same(g.source,dest))return {};
        switch(a){
            case Action::Main:v.page=Page::Main;return {true};
            case Action::EditPool:
                if(v.selectedPool&&state.find(v.selectedPool)){if(v.selectedPool!=state.edit)apply(edit(EditAction::Select,v.selectedPool));v.stepPage=v.selectedStep=0;}
                v.page=Page::Sequence;return {true};
            case Action::Sequence:v.page=Page::Sequence;return {true};
            case Action::Arrange:v.page=Page::Arrange;return {true};
            case Action::Detach:return {false,v.detached?Request::Dock:Request::Detach};
            case Action::Play:return {false,v.page==Page::Arrange?Request::PlayArrangement:Request::PlaySequence};
            case Action::Stop:return {false,Request::Stop};
            case Action::Rewind:return {false,Request::Rewind};
            case Action::SelectSequence:return {false,Request::SequencePicker};
            case Action::Name:return {false,Request::NamePicker};
            case Action::Duplicate:return {apply(edit(EditAction::Duplicate,s->id))};
            case Action::DeleteSequence:return {false,Request::DeletePicker};
            case Action::Bars:return {false,Request::BarsPicker};
            case Action::Meter:return {false,Request::MeterPicker};
            case Action::DefaultSpan:return {false,Request::DefaultSpanPicker};
            case Action::LoopEnabled:return {apply(edit(EditAction::Loop,s->id,0,s->loop.start,s->loop.end,0,!s->loopOn))};
            case Action::Clock:return {false,Request::ClockPicker};
            case Action::Tempo:return {false,Request::TempoPicker};
            case Action::Repeat:return {false,Request::RepeatPicker,idx};
            case Action::ArrangementLoop:return {apply(edit(EditAction::ArrangementLoop,0,0,0,0,0,!state.arrangementLoop))};
            case Action::New:if(apply(edit(EditAction::New))){v.stepPage=v.selectedStep=0;v.selectedPool=d.state().edit;return {true};}return {};
            case Action::Undo:return {apply(edit(EditAction::Undo))};
            case Action::Redo:return {apply(edit(EditAction::Redo))};
            case Action::Previous:if(v.page==Page::Arrange){if(v.blockPage)--v.blockPage;}else if(v.stepPage)--v.stepPage;return {true};
            case Action::Next:if(v.page==Page::Arrange)++v.blockPage;else ++v.stepPage;return {true};
            case Action::PoolPrevious:if(v.poolPage)--v.poolPage;return {true};
            case Action::PoolNext:++v.poolPage;return {true};
            case Action::SelectStep:v.selectedStep=idx;return {true};
            case Action::Chord:v.selectedStep=idx;return {true,idx<s->steps.size()&&s->steps[idx].chord.count?Request::Audition:Request::None,idx};
            case Action::Span:v.selectedStep=idx;return {true,Request::SpanPicker,idx};
            case Action::Length:return {false,Request::LengthPicker};
            case Action::Loop:return {false,Request::LoopPicker};
            case Action::ClearRest:return {apply(edit(EditAction::ClearStep,s->id,idx))};
            case Action::RemoveStep:return {apply(edit(EditAction::RemoveStep,s->id,idx))};
            case Action::InsertRest:return {apply(edit(EditAction::InsertRest,s->id,idx))};
            case Action::Mute:if(idx<s->steps.size()){const auto& step=s->steps[idx];return {apply(edit(EditAction::Timing,s->id,idx,step.span,step.gate,step.peak,!step.mute))};}return {};
            case Action::Pool:if(idx<state.pool.size()){v.selectedPool=state.pool[idx]->id;return {true};}return {};
            case Action::Block:v.selectedBlock=idx;return {true};
            case Action::Append:return {v.selectedPool&&bool(apply(edit(EditAction::InsertOccurrence,v.selectedPool,idx,1)))};
            case Action::EditBlock:if(idx<state.arrangement.size()){apply(edit(EditAction::Select,state.arrangement[idx].sequence));v.page=Page::Sequence;v.stepPage=v.selectedStep=0;return {true};}return {};
            case Action::Independent:if(idx<state.arrangement.size())return {apply(edit(EditAction::Independent,state.arrangement[idx].id))};return {};
            case Action::RemoveBlock:if(idx<state.arrangement.size())return {apply(edit(EditAction::RemoveOccurrence,state.arrangement[idx].id))};return {};
            default:return {};
        }
    }
    EditResult release(Document& d,PageState& v,const SequencePage& page,int x,int y){
        return release(d,v,page,x,y,[&](const EditCommand& cmd){return applyEdit(d,cmd);});
    }
    static bool externalCommand(const Document& d,const SequencePage& page,const Chord& chord,int x,int y,bool replace,EditCommand& cmd){
        const auto hit=page.hit(x,y);const auto* s=d.state().find(d.state().edit);
        if(!s||!chord.count||!chord.valid()||!chordAction(hit.action)||hit.index>=capacity)return false;
        auto at=hit.index;auto how=Document::Drop::FillOrExtend;
        if(at<s->steps.size()&&s->steps[at].chord.count){
            const int edge=std::max(3,hit.area.w/5);
            if(replace)how=Document::Drop::Replace;
            else if(x-hit.area.x<edge)how=Document::Drop::Insert;
            else if(x-hit.area.x>=hit.area.w-edge){how=Document::Drop::Insert;++at;}
            else return false;
        }else if(replace&&at<s->steps.size())how=Document::Drop::Replace;
        if(at>=capacity)return false;
        cmd=edit(EditAction::DropChord,s->id,at,uint64_t(how));cmd.chord=chord;cmd.revision=d.revision();return true;
    }
    bool capture(Document& d,const MemoryItem& captured){auto chord=Chord::fromMemory(captured);return chord.count&&d.append(d.state().edit,chord);}
};
} // namespace leia::seq
