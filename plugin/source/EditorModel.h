#pragma once
#include "PopupMenuGui.h"
#include "SmartDefaults.h"
#include "MusicalMemory.h"
#include "Performance.h"
#include "Feedback.h"
#include "OutputFeedback.h"
#include "MemoryEdits.h"
#include "ChordBankModel.h"
#include "Audition.h"
#include "EditorState.h"
#include "PluginHelp.h"
#include "MidiFileExport.h"
#include <array>
#include <functional>
#include <utility>

namespace leia::plugin {
// Non-audio model. The standalone renderer, chord list, picker, geometry,
// fonts and palette are reused rather than redrawn in a new toolkit.
class EditorModel {
public:
    using Values=std::array<unsigned,PresetParameters::count>;
    using Edit=std::pair<unsigned,unsigned>;
    using Edits=std::vector<Edit>;
    explicit EditorModel(EditorState* state=nullptr):state_(state?*state:localState_){}
    Values values{};
    chordsgui::View view{};
    chordsgui::Popup popup{};
    chordsgui::PopupMenu menu{};
    chordsgui::ScrollHold listBar{};
    int pressed=-1,pressedRow=-1,pressedKey=-1;
    std::string pressedName;
    int pressedValue=-1;
    bool eatRelease=false;
    double wheelRest=0;
    std::vector<std::string> items;
    std::vector<unsigned> codes;
    int picker=-1,current=-1,first=0;
    bool light=false;
    int zoom=0, requestedZoom=-1;
    bool takePresetApply(){return std::exchange(presetApply_,false);}
    bool takeProjectEdit(){return std::exchange(projectEdit_,false);}
    void reportPlatformNotice(const std::string& message){note(message);}
    bool takePaste(){return std::exchange(paste_,false);}
    std::string takeCopy(){return std::exchange(copy_,{});}
    enum class FileAction {None,LoadTuning,SaveTuning,ExportMidi,ExportSheet};
    FileAction takeFileAction(){return std::exchange(fileAction_,FileAction::None);}
    void fileAction(FileAction action,const std::string& path){
        if(path.empty())return;
        const auto p=std::filesystem::u8path(path);
        const auto stem=p.stem().u8string();
        if(action==FileAction::LoadTuning){
            std::string text;
            if(!readFile(path,text)){note("COULD NOT READ SCALA FILE");return;}
            const auto mask=mpk225::SmartHarmony::scaleMask(0,router_.map.settings().scale);
            const auto parsed=tuning::parseScl(text,stem,mask);
            if(!parsed.ok){note(parsed.error);return;}
            state_.tuning=parsed.table;
            router_.tuning=state_.tuning;
            projectEdit_=true;
            note("LOADED TUNING: "+state_.tuning.name);
        }else if(action==FileAction::SaveTuning){
            auto kbm=p;
            kbm.replace_extension(".kbm");
            const bool saved=writeFile(path,tuning::sclText(state_.tuning,stem))&&
                writeFile(kbm.u8string(),tuning::kbmText(values[3],stem));
            note(saved?"WROTE SCALA SCALE AND KEYBOARD MAPPING":"COULD NOT WRITE BOTH SCALA FILES");
        }else{
            MidiExportOptions options;
            options.bpm=state_.exportPrefs.bpm;
            options.channel=state_.exportPrefs.channel;
            options.stepTicks=state_.exportPrefs.beats*options.ppq;
            options.middleC=router_.middleC;
            const bool saved=action==FileAction::ExportMidi
                ? chordsgui::writeFile(path,midiFileBytes(memoryView_.items(),options))
                : writeFile(path,chordSheet(memoryView_.items(),options));
            note(saved?"SKETCH EXPORTED":"COULD NOT WRITE SKETCH EXPORT");
        }
    }
    FeedbackFrame feedback{};
    OutputSnapshot output{};
    bool setOutput(const OutputSnapshot& next){
        const bool changed=next.available!=output.available||next.pitches!=output.pitches;
        output=next;return changed;
    }
    MemoryMeta memoryMeta{};
    static constexpr unsigned memEditId=2000;
    static constexpr int contextPicker=10000;
    struct Drag {
        MemoryItem item;
        int source=-1,from=-1,x=0,y=0,pageHover=-1;
        uint64_t revision=0;
        bool active=false;
    } drag;
    unsigned holdKey=0;
    int holdId=-1;
    uint64_t holdToken=0;
    MemoryItem heldItem{};
    std::vector<AuditionCommand> takeAuditions(){return std::exchange(auditionEvents_,{});}
    std::vector<MemoryCommand> takeMemoryEdits(){return std::exchange(memoryEvents_,{});}
    int takePage(){return std::exchange(pendingPage_,-1);}
    bool dragging()const{return drag.source>=0;}
    void renewHold(){if(holdToken)auditionEvents_.push_back({0,holdToken,0,2,{}});}
    void stopHold(){
        if(holdToken)auditionEvents_.push_back({0,holdToken,0,0,{}});
        holdId=-1;holdKey=0;holdToken=0;heldItem={};
    }
    static MemoryItem fromStored(const StoredNotes& item){
        return makeMemoryItem(item.notes.data(),item.velocity.data(),item.count,item.name.data());
    }
    static MemoryItem fromCapture(const Capture& a){
        if(!a.valid())return {};
        uint8_t notes[6]{},vel[6]{};
        for(unsigned i=0;i<a.count();++i){notes[i]=uint8_t(a.note(i));vel[i]=uint8_t(a.velocity(i));}
        const auto name=a.name[0]|| (a.mode()<2&&a.root()<12&&a.bass()<12)?captureName(a):std::string();
        return makeMemoryItem(notes,vel,uint8_t(a.count()),name);
    }
    static Capture toCapture(const MemoryItem& m){
        if(!m.valid())return {};
        return Capture::make(0,0,0,127,127,0,5,m.notes,m.velocity,m.count,m.name.c_str());
    }
    int cellIndex(int id)const{
        if(id<chordsgui::C_MEM0||id>=chordsgui::C_MEM0+chordsgui::kMemCells)return -1;
        const unsigned ix=values[24]*8+unsigned(id-chordsgui::C_MEM0);
        return ix<count_?int(ix):-1;
    }
    void refreshBank(){
        if(!bankGraph_)return;
        if(pendingBankSave_.valid()&&memoryMeta.revision!=pendingBankRevision_){
            for(size_t i=0;i<bankGraph_->records.size();++i)if(fromStored(bankGraph_->records[i].item)==pendingBankSave_){view.bankSelected=bankGraph_->records[i].id;view.bankPage=unsigned(i)/8;break;}
            pendingBankSave_={};
        }
        chordsgui::fillBank(view,*bankGraph_,memoryMeta.revision,[](const StoredNotes& item){return fromStored(item);},router_.middleC,memoryMeta.revision&&feedback.last.valid(),count_>=sketchCapacity);
    }
    void saveBank(const MemoryItem& item){
        if(!bankGraph_||!memoryMeta.revision||!item.valid())return;
        for(size_t i=0;i<bankGraph_->records.size();++i)if(fromStored(bankGraph_->records[i].item)==item){view.bankSelected=bankGraph_->records[i].id;view.bankPage=unsigned(i)/8;refreshBank();return;}
        if(refuseIfBankFull(item))return;
        pendingBankSave_=item;pendingBankRevision_=memoryMeta.revision;queueEdit(MemAction::SaveBank,0,0,toCapture(item));
    }
    bool isHoldControl(int id)const{
        using namespace chordsgui;
        return isBankCell(id)||(id>=C_MEM0&&id<C_MEM0+kMemCells)||(id>=C_FIT0&&id<C_FIT0+kFitCells)||id==C_MEM_PREV||id==C_MEM_NEXT;
    }
    bool startHold(int id,unsigned key=0){
        using namespace chordsgui;
        if(!isHoldControl(id))return false;
        stopHold();
        int ix=cellIndex(id);
        MemoryItem item;
        if(id==C_MEM_PREV||id==C_MEM_NEXT){
            const auto* next=id==C_MEM_NEXT?memoryView_.next():memoryView_.previous();
            if(!next)return true;
            ix=memoryView_.cursor();
        }
        if(isBankCell(id)){const int n=id-C_BANK0;if(view.bankView&&view.bankId[n]){item=view.bankItem[n];view.bankSelected=view.bankId[n];refreshBank();}}
        else if(ix>=0){
            if(const auto* m=memoryView_.at(ix))item=*m;
            memoryView_.select(ix);
            if(unsigned(ix/8)!=values[24])pendingPage_=ix/8;
        }else if(id>=C_FIT0&&id<C_FIT0+kFitCells&&view.fitSet[id-C_FIT0])item=view.fitItem[id-C_FIT0];
        if(!memoryMeta.revision||!item.valid())return true;
        static std::atomic<uint64_t> nextToken{1};
        holdToken=nextToken.fetch_add(1);holdId=id;holdKey=key;heldItem=item;
        auditionEvents_.push_back({memoryMeta.revision,holdToken,uint64_t(ix+1),1,toCapture(item)});
        return true;
    }
    bool keyHold(int id,unsigned key,bool repeated){
        if(!isHoldControl(id))return false;
        if(!repeated&&controls()[id].enabled)startHold(id,key);
        return true;
    }
    bool keyRelease(unsigned key){
        if(holdKey&&holdKey==key){stopHold();return true;}
        return false;
    }
    void clearDrag(){
        drag={};view.sketchDragging=false;view.sketchDrop=-1;view.sketchLiftCell=-1;
        view.sketchDragHint.clear();view.sketchDragLabel.clear();view.sketchDragX=view.sketchDragY=0;
    }
    MemoryItem sourceItem(int id,int row){
        using namespace chordsgui;
        const int ix=cellIndex(id);
        if(ix>=0){const auto* m=memoryView_.at(ix);return m?*m:MemoryItem{};}
        if(id>=C_FIT0&&id<C_FIT0+kFitCells)return view.fitSet[id-C_FIT0]?view.fitItem[id-C_FIT0]:MemoryItem{};
        if(id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells){
            return fromCapture(feedback.trail[id-C_TRAIL0]);
        }
        const bool tile=id>=C_TILE0&&id<C_TILE0+12;
        const bool list=id==C_LIST&&row>=0&&row<int(view.rows.size())&&!view.rows[row].header;
        if(!tile&&!list)return {};
        const int pc=tile?id-C_TILE0:view.selKey;
        const auto key=uint8_t(60+pc),vel=router_.lastVelocity;
        if(router_.bypass)return tile?makeMemoryNote(key,vel):MemoryItem{};
        auto copy=std::make_unique<ChordRouter>(router_);
        if(copy->mode==ChordPlayMode::Sketch)copy->mode=ChordPlayMode::Smart;
        copy->layout=mpk225::KeyLayout::Chromatic;copy->pins.clearAll();copy->strum=false;copy->latch=false;
        copy->lastPlayed={};
        if(list&&!applyRow(*copy,uint8_t(pc),view.rows[row]))return {};
        auto silent=[](uint32_t){};
        copy->play(key,vel,0,silent);return copy->lastPlayed;
    }
    void armDrag(int id,int x,int y,int row=-1){
        if(!memoryMeta.revision||view.bankView)return;
        const auto item=sourceItem(id,row);
        if(!item.valid())return;
        drag={item,id,cellIndex(id),x,y,-1,memoryMeta.revision,false};
    }
    int dropCell(int x,int y)const{
        using namespace chordsgui;
        const auto l=layout(view);
        for(int i=0;i<kMemCells;++i){auto r=l.r[C_MEM0+i];if(i+1<kMemCells)r.w+=kGap;if(r.contains(x,y))return i;}
        return -1;
    }
    bool sketchArea(int x,int y)const{
        using namespace chordsgui;
        const auto l=layout(view);
        return Rect{kMargin,l.rowMemActions,kContentW,l.rowMem+kCtlH-l.rowMemActions}.contains(x,y);
    }
    bool moveDrag(int x,int y){
        using namespace chordsgui;
        if(!dragging())return false;
        if(drag.revision!=memoryMeta.revision){cancel();return true;}
        if(!drag.active){
            const int threshold=std::max(4,kPitch/4);
            if(std::abs(x-drag.x)<threshold&&std::abs(y-drag.y)<threshold)return false;
            drag.active=true;stopHold();pressed=-1;view.pressed=-1;
        }
        const auto l=layout(view);
        int page=-1;
        if(l.r[C_MEM_LEFT].contains(x,y))page=C_MEM_LEFT;
        if(l.r[C_MEM_RIGHT].contains(x,y))page=C_MEM_RIGHT;
        if(page>=0&&page!=drag.pageHover){
            if(page==C_MEM_LEFT&&values[24])pendingPage_=int(values[24])-1;
            if(page==C_MEM_RIGHT&&(values[24]+1)*8<count_)pendingPage_=int(values[24])+1;
        }
        drag.pageHover=page;
        const int pg=pendingPage_>=0?pendingPage_:int(values[24]);
        const int cell=dropCell(x,y),end=int(count_)-(drag.from>=0?1:0);
        const bool full=drag.from<0&&count_>=sketchCapacity;
        view.sketchDragging=true;
        view.sketchDrop=cell<0||full?-1:std::min(pg*8+cell,end)-pg*8;
        view.sketchLiftCell=drag.from>=0&&drag.from/8==pg?drag.from%8:-1;
        const auto label=itemLabel(drag.item,router_.middleC);
        view.sketchDragLabel=label;view.sketchDragX=x;view.sketchDragY=y;
        view.sketchDragHint=full?"SKETCH FULL; ESC CANCELS":cell>=0?(drag.from>=0?"DROP TO MOVE ":"DROP TO INSERT ")+label+"; ESC CANCELS":
            drag.from>=0&&!sketchArea(x,y)?"DROP TO REMOVE "+label+"; ESC CANCELS":page>=0?"MOVE TO A SKETCH CELL; ESC CANCELS":"DRAG TO A SKETCH CELL; ESC CANCELS";
        return true;
    }
    void queueEdit(MemAction action,unsigned index=0,unsigned dest=0,Capture capture={}){
        if(capture.count()&&action!=MemAction::UnassignKey&&refuseIfBankFull(fromCapture(capture)))return;
        memoryEvents_.push_back({memoryMeta.revision,uint64_t(action),index,dest,capture});
    }
    void finishDrag(int x,int y){
        using namespace chordsgui;
        const auto d=drag;clearDrag();stopHold();pressed=-1;view.pressed=-1;
        if(d.revision!=memoryMeta.revision)return;
        if(d.from>=0){const auto* m=memoryView_.at(d.from);if(!m||*m!=d.item)return;}
        const int cell=dropCell(x,y);
        if(cell>=0){
            const int at=std::min(int(count_),int(values[24])*8+cell);
            if(d.from<0){
                if(count_>=sketchCapacity)return;
                queueEdit(MemAction::Insert,unsigned(at),0,toCapture(d.item));
                pendingPage_=at/8;view.focus=C_MEM0+at%8;
            }else if(count_){
                const int to=std::min(at,int(count_)-1);
                if(to==d.from)return;
                queueEdit(MemAction::MoveSelect,unsigned(d.from),unsigned(to));
                pendingPage_=to/8;view.focus=C_MEM0+to%8;
            }
        }else if(d.from>=0&&!sketchArea(x,y)){
            queueEdit(MemAction::Remove,unsigned(d.from));view.focus=C_STORE;
        }
    }
    bool openContext(int id,int x,int y,bool keyboard=false){
        using namespace chordsgui;
        const int ix=cellIndex(id);
        const bool suggestion=id>=C_FIT0&&id<C_FIT0+kFitCells&&view.fitSet[id-C_FIT0];
        const bool trail=id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells;
        const bool bankCell=isBankCell(id)&&view.bankView&&view.bankId[id-C_BANK0];
        const int row=id==C_LIST?(keyboard?view.listCursor:listRowAt(view,x,y)):-1;
        const bool list=id==C_LIST&&row>=0&&row<int(view.rows.size())&&!view.rows[row].header;
        const bool external=suggestion||trail||(id>=C_TILE0&&id<C_TILE0+12)||id==C_KEEP||list;
        if(!memoryMeta.revision||(!external&&!bankCell&&ix<0))return false;
        contextBank_=bankCell;contextRecord_=bankCell?view.bankId[id-C_BANK0]:(!external&&bankGraph_&&ix>=0&&size_t(ix)<bankGraph_->steps.size()?bankGraph_->steps[size_t(ix)].record:0);
        contextLast_=feedback.last;
        contextSuggestion_=external?(id==C_KEEP?fromCapture(feedback.trail[0]):
            trail?fromCapture(feedback.trail[id-C_TRAIL0]):sourceItem(id,row)):MemoryItem{};
        contextAssign_=bankCell?view.bankItem[id-C_BANK0]:external?contextSuggestion_:(memoryView_.at(ix)?*memoryView_.at(ix):MemoryItem{});
        contextX_=x;contextY_=y;contextUnassign_=-1;
        if(external&&!contextSuggestion_.valid())return false;
        if((trail||id==C_KEEP)&&view.mode!=3){
            const auto key=uint8_t(feedback.trail[id==C_KEEP?0:id-C_TRAIL0].key());
            if(router_.pins.holds(key,contextAssign_.notes,contextAssign_.count))contextUnassign_=key;
        }
        stopHold();clearDrag();pressed=-1;view.pressed=-1;
        Popup p;
        if(bankCell){const int cell=id-C_BANK0;p=bankCellPopup(itemLabel(contextAssign_,router_.middleC),view.bankKeys[cell],view.bankSteps[cell],count_>=sketchCapacity,view.mode!=3&&contextAssign_.count<=5);}
        else if(external)p=suggestionCellPopup(itemLabel(contextSuggestion_,router_.middleC),count_>=sketchCapacity,
            view.mode!=3&&contextAssign_.count<=5,suggestion?"TRY NEXT":trail||id==C_KEEP?"LAST PLAYED":"CHORD",
            contextUnassign_>=0?"UNASSIGN "+noteNameOctave(uint8_t(contextUnassign_),router_.middleC):"",bankGraph_!=nullptr);
        else{
            const auto* m=memoryView_.at(ix);if(!m)return false;
            SavedCellState state;state.index=ix;state.count=int(count_);state.label=upper(itemLabel(*m,router_.middleC));
            state.played=feedback.last.valid();state.full=count_>=sketchCapacity;state.assignable=view.mode!=3&&contextAssign_.valid()&&contextAssign_.count<=5;state.explore=bankGraph_!=nullptr;
            p=savedCellPopup(state);
        }
        const auto b=p.bounds();
        const int dx=std::clamp(x,0,std::max(0,kW-b.w))-b.x;
        const int dy=std::clamp(y,0,std::max(0,viewH(view)-b.h))-b.y;
        for(auto& r:p.panels){r.x+=dx;r.y+=dy;}
        for(auto& c:p.cells){c.r.x+=dx;c.r.y+=dy;}
        for(auto& t:p.texts){t.x+=dx;t.y+=dy;}
        picker=contextPicker;contextIndex_=ix;contextRevision_=memoryMeta.revision;
        menu=PopupMenu::flat(std::move(p));if(keyboard)menu.useKeys(true);syncPopup();return true;
    }
    void assignmentPopup(chordsgui::Popup p,int which){
        using namespace chordsgui;
        const auto b=p.bounds();
        const int dx=std::clamp(contextX_,0,std::max(0,kW-b.w))-b.x;
        const int dy=std::clamp(contextY_,0,std::max(0,viewH(view)-b.h))-b.y;
        for(auto& r:p.panels){r.x+=dx;r.y+=dy;}
        for(auto& c:p.cells){c.r.x+=dx;c.r.y+=dy;}
        for(auto& t:p.texts){t.x+=dx;t.y+=dy;}
        picker=which;menu=PopupMenu::flat(std::move(p));menu.useKeys(true);syncPopup();
    }
    Edits contextAction(int cmd){
        using namespace chordsgui;
        if(contextRevision_!=memoryMeta.revision)return {};
        if(cmd==SC_EXPLORE&&contextAssign_.valid()){chooseFitSource(view,contextAssign_,unsigned(feedback.sequence));update(values,nullptr,true);return {};}
        if(contextBank_){
            if(cmd==SC_ADD_SUGGESTION&&count_<sketchCapacity)queueEdit(MemAction::AppendBank,contextRecord_);
            if(cmd==SC_DELETE_BANK)queueEdit(MemAction::DeleteBank,contextRecord_);
            return {};
        }
        if(contextSuggestion_.valid()){
            if(cmd==SC_SAVE_BANK)saveBank(contextSuggestion_);
            if(cmd==SC_ADD_SUGGESTION&&count_<sketchCapacity)
                queueEdit(MemAction::Store,0,0,toCapture(contextSuggestion_));
            if(cmd==SC_UNASSIGN_KEY&&contextUnassign_>=0&&view.mode!=3)
                queueEdit(MemAction::UnassignKey,unsigned(contextUnassign_),0,toCapture(contextSuggestion_));
            return {};
        }
        const int ix=contextIndex_;
        if(ix<0||ix>=int(count_))return {};
        switch(cmd){
            case SC_INSERT:if(contextLast_.valid()&&count_<sketchCapacity){queueEdit(MemAction::Insert,unsigned(ix),0,contextLast_);pendingPage_=ix/8;}break;
            case SC_REPLACE:if(contextLast_.valid())queueEdit(MemAction::Replace,unsigned(ix),0,contextLast_);break;
            case SC_LEFT:case SC_RIGHT:{
                const int to=ix+(cmd==SC_LEFT?-1:1);if(to<0||to>=int(count_))break;
                queueEdit(MemAction::Move,unsigned(ix),unsigned(to));pendingPage_=to/8;
                if(view.focus>=C_MEM0&&view.focus<C_MEM0+kMemCells)view.focus=C_MEM0+to%8;
                break;
            }
            case SC_DELETE:queueEdit(MemAction::Remove,unsigned(ix));if(view.focus>=C_MEM0&&view.focus<C_MEM0+kMemCells&&ix==int(count_)-1)view.focus=C_STORE;break;
            default:break;
        }
        return {};
    }
    Edits editFocused(bool remove,int direction=0){
        using namespace chordsgui;
        const int ix=cellIndex(view.focus);
        if(ix<0||picker>=0||dragging())return {};
        stopHold();
        if(remove){queueEdit(MemAction::Remove,unsigned(ix));if(ix==int(count_)-1)view.focus=C_STORE;}
        else{
            const int to=ix+direction;if(to<0||to>=int(count_))return {};
            queueEdit(MemAction::Move,unsigned(ix),unsigned(to));pendingPage_=to/8;view.focus=C_MEM0+to%8;
        }
        return {};
    }
    MemoryCommand command(unsigned action,unsigned arg)const{
        MemoryCommand c{};c.revision=memoryMeta.revision;c.action=action;
        if(action==unsigned(MemAction::Pin)||action==unsigned(MemAction::TogglePin)){
            if(arg<feedback.trail.size())c.capture=feedback.trail[arg];
        }else if(action==unsigned(MemAction::Store))c.capture=feedback.last;
        else if(action==unsigned(MemAction::UndoPin)&&feedback.trail[0].count())c.index=feedback.trail[0].key();
        else c.index=arg;
        return c;
    }
    bool setFeedback(const FeedbackFrame& next){
        if(!next.valid()||std::memcmp(&next,&feedback,sizeof(next))==0)return false;
        if(next.sequence!=feedback.sequence&&next.last.count()){
            // A newly performed chord replaces a stale KEEP/TRAIL refusal. Auditions (mode 5)
            // and other notices (preset load, panic) are not cleared by playing.
            if(refusal_&&next.last.mode()!=5){notice_.clear();refusal_=false;}
            if(next.last.mode()<3)view.selKey=int(next.last.target()%12);
        }
        feedback=next;return true;
    }
    static std::string captureName(const Capture& a){
        if(a.name[0])return a.name.data();
        if(a.mode()<2&&a.root()<12&&a.bass()<12&&a.type()<unsigned(mpk225::ChordType::Count)){
            char name[96]{};
            mpk225::formatChordName(name,sizeof(name),uint8_t(a.root()),static_cast<mpk225::ChordType>(a.type()),uint8_t(a.bass()));
            return name;
        }
        uint8_t notes[6]{};for(unsigned i=0;i<a.count();++i)notes[i]=uint8_t(a.note(i));
        return noteNamesText(notes,a.count(),4);
    }
    static unsigned maximum(unsigned id){
        static constexpr unsigned max[]={1,static_cast<unsigned>(mpk225::ChordType::Count)-1,1,11,
            static_cast<unsigned>(mpk225::ScaleMode::Count)-1,3,2,6,1,mpk225::kMaxLeadTarget,
            choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,choiceMax,
            1,sketchStartCount()-1,sketchPages-1,1,2,1,20,1,26,1,1,1,16,1,1};
        return id<37?max[id]:0;
    }
    bool update(const Values& next,const MusicalMemory* memory=nullptr,bool force=false,const PluginChordBank::State* graph=nullptr){
        if(graph)bankGraph_=graph;
        if(!force&&ready_&&next==values&&memory==nullptr)return false;
        const int oldCurrent=chordsgui::currentRow(view.rows);
        const auto oldTitle=view.listTitle;
        const int oldKey=seenKey_;
        const int oldTop=view.listTop;
        const bool wasReady=ready_;
        values=next;ready_=true;
        for(unsigned i=0;i<values.size();++i)values[i]=std::min(values[i],maximum(i));
        using namespace mpk225;
        auto& r=router_;
        SmartChordSettings settings{};
        settings.tonic=static_cast<uint8_t>(values[3]);settings.scale=static_cast<ScaleMode>(values[4]);
        settings.colour=static_cast<ChordColour>(values[5]);settings.range=static_cast<ChordRange>(values[6]);
        settings.target=values[9]?static_cast<uint8_t>(values[9]-1):kNoLeadTarget;
        r.map.setSettings(settings);
        for(unsigned i=0;i<12;++i){
            const unsigned choice=values[10+i];
            r.map.setChoice(static_cast<uint8_t>(i),choice?StoredChordChoice{true,static_cast<ChordType>((choice-1)/12),static_cast<uint8_t>((choice-1)%12)}:StoredChordChoice{});
        }
        r.bypass=values[0]!=0;r.mode=values[22]?ChordPlayMode::Sketch:values[2]?ChordPlayMode::Smart:ChordPlayMode::Free;
        const auto type=static_cast<ChordType>(values[1]);
        r.family=ChordFamilies::familyOf(type);r.shape=ChordFamilies::indexInFamily(type);
        r.style=static_cast<VoicingStyle>(values[7]);r.layout=static_cast<KeyLayout>(values[8]);
        r.sketchStart=startForIndex(values[23]);
        r.strum=values[25]!=0;r.strumDir=static_cast<StrumDirection>(values[26]);
        r.strumLength=static_cast<StrumLength>(values[27]);r.strumMs=fixedStrumMs(values[28]);
        r.syncTempo=values[29]!=0;r.strumRate=values[30];r.humanize=values[31]!=0;
        r.latch=values[32]!=0;r.bassNote=values[33]!=0;r.bassChannel=static_cast<uint8_t>(values[34]);r.snap=values[36]!=0;
        r.tuning=state_.tuning;
        if(memory){
            r.pins.clearAll();
            for(unsigned i=0;i<128;++i)if(memory->pins[i].count){
                const auto& p=memory->pins[i];r.pins.set(uint8_t(i),p.notes.data(),p.count,p.name.data());
                r.pins.canUndo[i]=false;
            }
        }
        r.trail.clear();
        for(int i=int(feedback.trail.size())-1;i>=0;--i){
            const auto& a=feedback.trail[i];if(!a.count())continue;
            TrailEntry e{};e.key=uint8_t(a.key());e.count=uint8_t(a.count());e.name=captureName(a);
            for(unsigned n=0;n<e.count;++n){e.notes[n]=uint8_t(a.note(n));e.velocity[n]=uint8_t(a.velocity(n));}
            e.mode=a.mode()==2?TrailMode::Pinned:a.mode()==1?TrailMode::Free:TrailMode::Smart;
            e.type=int(a.type());r.trail.push(e);
        }
        chordsgui::fillFromRouter(view,r,view.selKey,knob_);
        view.playing=(feedback.status&4096)!=0;
        if(!r.bypass&&view.mode!=3)for(unsigned i=0;i<12;++i)view.held[i]=(feedback.status&(1u<<i))!=0;
        if(!r.bypass&&view.mode!=3&&feedback.last.count()&&feedback.last.mode()<3&&feedback.last.target()%12==unsigned(view.selKey)){
            uint8_t notes[6]{};for(unsigned i=0;i<feedback.last.count();++i)notes[i]=uint8_t(feedback.last.note(i));
            view.sent=noteNamesText(notes,feedback.last.count(),r.middleC);
        }
        view.light=light;view.controlColours=state_.controlColours;view.zoom=zoom;view.input="DAW EVENTS";view.output="DAW EVENTS";
        if(view.preset!=state_.presetName){
            const auto user=std::find_if(state_.userPresets.begin(),state_.userPresets.end(),
                [&](const UserPreset& p){return p.name==state_.presetName;});
            view.presetName=user!=state_.userPresets.end()?state_.presetName:std::string{};
        }
        view.preset=state_.presetName;
        view.protectInput=false;view.status="HOST MIDI ROUTING";view.inOk=view.outOk=view.statusOk=true;
        chordsgui::setOutputPitches(view,output.pitches,output.available!=0,r);
        view.lastLine=!notice_.empty()?notice_:feedback.last.count()?"PLAYED: "+captureName(feedback.last):"VST3: MIDI INPUT AND OUTPUT ARE ROUTED BY THE HOST";
        if(view.mode==2&&!values[35])view.lastLine="LEGACY FREE: SELECT FREE TO ENABLE STANDALONE VOICING";
        // Same rules as the standalone refreshAll: only new lists and a
        // changed active chord reposition the cursor; a wheel/drag or key
        // navigation is not undone by a refresh, nor by unrelated automation.
        const int current=chordsgui::currentRow(view.rows),n=int(view.rows.size());
        if(!wasReady||view.selKey!=oldKey||view.listTitle!=oldTitle){
            view.listCursor=current>=0?current:chordsgui::listMove(view.rows,-1,1);
            view.listTop=chordsgui::listTopFor(0,view.listCursor,n);
        }else if(current>=0&&current!=oldCurrent){
            view.listCursor=current;view.listTop=chordsgui::listTopFor(oldTop,current,n);
        }
        seenKey_=view.selKey;
        if(memory&&(memoryMeta.revision!=loadedRevision_||memory!=loadedMemory_||!memoryMeta.revision)){
            std::vector<MemoryItem> projected;projected.reserve(memory->size);
            for(unsigned i=0;i<memory->size;++i)projected.push_back(fromStored(memory->sketch[i]));
            (void)memoryView_.loadProjection(std::move(projected));
            loadedMemory_=memory;loadedRevision_=memoryMeta.revision;
        }
        if(memoryMeta.cursor&&memoryMeta.cursor<=unsigned(memoryView_.size()))memoryView_.select(int(memoryMeta.cursor-1));
        else if(memoryView_.cursor()>=0)memoryView_.rewind();
        memoryView_.setPage(int(values[24]));
        memoryView_.setWrap(state_.sketchWrap);
        if(feedback.last.valid()&&feedback.last.mode()!=5)r.lastVelocity=uint8_t(feedback.last.velocity(0));
        r.lastPlayed=fromCapture(feedback.last);r.lastPlayedCount=unsigned(feedback.sequence);r.lastHeard=feedback.last.mode()==5;
        r.auditionCount=holdToken||(feedback.status&8192)?1:0;
        if(holdToken){r.lastHeard=true;r.lastPlayed=heldItem;}
        view.memGlobalHistory=true;
        chordsgui::fillMemory(view,memoryView_,r);
        view.memCanStep=memoryMeta.revision&&!memoryView_.empty();
        view.memState="SKETCH";view.memCanLeft=values[24]>0;view.memCanRight=false;
        if(memory){
            count_=memory->size;
            for(unsigned i=0;i<8;++i){
                unsigned n=values[24]*8+i;view.memSet[i]=n<count_;
                view.mem[i]=n<count_?std::string(memory->sketch[n].name.data()):"";
                view.memOn[i]=n<count_&&(view.mode!=3?memoryMeta.cursor==n+1:
                    (holdToken&&holdId==chordsgui::C_MEM0+int(i))||((feedback.status>>14)&(1u<<i)));
                view.memFull[i].clear();
                if(n<count_){
                    const auto& stored=memory->sketch[n];
                    if(view.mem[i].empty())view.mem[i]=noteNamesText(stored.notes.data(),stored.count,r.middleC);
                    view.memFull[i]=std::to_string(n+1)+" OF "+std::to_string(count_)+", "+view.mem[i]+": "+noteNamesText(stored.notes.data(),stored.count,r.middleC);
                }
            }

        }
        view.memCanRight=(values[24]+1)*8<count_;view.memAny=count_>0;
        if(view.mode==3&&feedback.last.count()&&feedback.last.mode()==3&&view.playing){
            view.sketchSound=captureName(feedback.last);
            view.sketchStatus="PLAYING MIDI "+noteNameOctave(uint8_t(feedback.last.key()),r.middleC);
        }
        view.canKeep=memoryMeta.revision&&view.mode!=3&&feedback.trail[0].count();
        view.canUndo=view.canKeep&&memoryMeta.canUndoPin(feedback.trail[0].key());
        view.memCanStore=memoryMeta.revision&&feedback.last.valid()&&count_<sketchCapacity;
        view.memGlobalHistory=true;
        view.memCanUndo=memoryMeta.revision&&memoryMeta.canUndoSketch();
        view.memCanRedo=memoryMeta.revision&&memoryMeta.canRedoSketch();
        view.sketchCount=count_;view.sketchPage=values[24];view.sketchPages=std::max(1u,(count_+7)/8);
        if(count_){
            view.memState="SKETCH: "+std::to_string(count_)+(count_==1?" CHORD":" CHORDS");
            if(memory&&memoryMeta.cursor&&memoryMeta.cursor<=count_){
                const auto& item=memory->sketch[memoryMeta.cursor-1];
                const auto label=item.name[0]?std::string(item.name.data()):noteNamesText(item.notes.data(),item.count,r.middleC);
                view.memState="SKETCH "+std::to_string(memoryMeta.cursor)+"/"+std::to_string(count_)+": "+label;
            }
            if(count_>8)view.memState+=", PAGE "+std::to_string(values[24]+1)+"/"+std::to_string((count_+7)/8);
        }else view.memState="SKETCH EMPTY: PLAY, THEN ADD";
        refreshBank();
        if(menu.panel){refreshPresetActions();syncPopup();}
        return true;
    }
    void applyHostControls(std::vector<chordsgui::Control>& cs)const{
        using namespace chordsgui;

        for(int id:{C_INPUT,C_OUTPUT,C_NEVER_SEND})
            cs[id].enabled=false;
        cs[C_NEVER_SEND].label="MIDI ROUTING IS MANAGED BY THE HOST";
        cs[C_NEVER_SEND].on=false;
        for(int i=0;i<8;++i){cs[C_MEM0+i].enabled=memoryMeta.revision&&view.memSet[i];cs[C_BANK0+i].enabled=memoryMeta.revision&&view.bankId[i];}
        cs[C_BANK_SAVE].enabled=memoryMeta.revision&&view.bankCanSave;cs[C_BANK_APPEND].enabled=memoryMeta.revision&&view.bankCanAppend;
        for(int i=0;i<chordsgui::kTrailCells;++i)cs[C_TRAIL0+i].enabled=memoryMeta.revision&&view.mode!=3&&view.trailSet[i];
        if(!memoryMeta.revision)cs[C_CLEAR_PINS].enabled=false;
        for(int i=0;i<chordsgui::kFitCells;++i)cs[C_FIT0+i].enabled=memoryMeta.revision&&view.fitSet[i];
    }
    std::vector<chordsgui::Control> controls()const{
        auto cs=chordsgui::controls(view);
        applyHostControls(cs);
        return cs;
    }
private:
    mutable std::vector<chordsgui::Control> renderControls_;
public:
    void renderInto(chordsgui::Canvas& c)const{
        using namespace chordsgui;
        const int height=viewH(view);
        if(c.w!=kW||c.h!=height)c=Canvas(kW,height);
        auto& cs=renderControls_;
        chordsgui::controls(view,cs);
        chordsgui::render(view,c,cs);
        std::array<bool,C_COUNT> enabled{};
        for(const auto& ctl:cs)if(ctl.visible)enabled[ctl.id]=ctl.enabled;
        applyHostControls(cs);
        for(const auto& ctl:cs){
            if(!ctl.visible)continue;
            if(ctl.id==C_NEVER_SEND||(!ctl.enabled&&enabled[ctl.id]))drawControl(c,ctl,view);
        }
        if(picker>=0)drawPopup(c,popup);
    }
    chordsgui::Canvas render()const{
        chordsgui::Canvas c(chordsgui::kW,chordsgui::viewH(view));
        renderInto(c);
        return c;
    }
    void syncPopup(){popup=menu.p;first=menu.first;}
    void scroll(int delta){
        using namespace chordsgui;
        if(picker>=0){menu.wheel(delta);syncPopup();}
        else view.listTop=listTopFor(view.listTop+delta,-1,int(view.rows.size()));
    }
    void dismiss(){
        picker=-1;items.clear();codes.clear();menu={};popup={};
        view.deleteArmed=view.replaceArmed=false;
        view.popupHint.clear();
    }
    bool paging()const{return picker>=0?menu.bar.paging():listBar.paging();}
    void repeatScroll(){
        using namespace chordsgui;
        if(picker>=0){menu.barRepeat();syncPopup();}
        else if(listBar.paging())view.listTop=scrollStep(listBar,scrollTrack(layout(view).list),int(view.rows.size()),kListRows,view.listTop);
    }
    void cancel(){
        pressed=pressedRow=pressedKey=-1;view.pressed=-1;listBar={};eatRelease=false;
        dismiss();clearDrag();stopHold();rightDown_=false;view.hover=-1;view.clearPinsArmed=false;
    }
    void mouseDown(int x,int y,bool left=true,bool shift=false,int clicks=1){
        using namespace chordsgui;
        eatRelease=false;pressed=pressedRow=pressedKey=-1;view.pressed=-1;
        if(picker>=0){
            if(!popup.inside(x,y)){dismiss();eatRelease=true;return;}
            if(left&&!menu.barPress(x,y)&&menu.help)menu.helpPress(x,y,shift,clicks);
            syncPopup();return;
        }
        clearDrag();stopHold();rightDown_=!left;
        if(!left)return;
        const auto cs=controls();const int id=hitTest(cs,x,y);
        if(id==C_LIST&&cs[id].enabled){
            auto f=scrollPress(listBar,scrollTrack(layout(view).list),int(view.rows.size()),kListRows,view.listTop,x,y);
            if(listBar.held()){view.listTop=f;return;}
        }
        view.focusCues=false;
        if(id<0||!cs[id].enabled||id==C_SKETCH||id==C_BANK_INFO)return;
        if(canFocus(cs[id]))view.focus=id;
        if(id==C_LIST){
            const int row=listRowAt(view,x,y);
            if(row<0||view.rows[row].header)return;
            pressedRow=row;pressedKey=view.selKey;pressedName=view.rows[row].name;pressedValue=view.rows[row].value;
            armDrag(id,x,y,row);
        }
        if(id!=C_LIST)armDrag(id,x,y);
        pressed=id;view.pressed=id;
        pressedSequence_=feedback.sequence;pressedRevision_=memoryMeta.revision;
        startHold(id);
    }
    void mouseMove(int x,int y){
        using namespace chordsgui;
        if(picker>=0){
            if(menu.bar.held())menu.barMove(x,y);else if(!menu.helpDrag(x,y))menu.hover(x,y);
            syncPopup();return;
        }
        if(listBar.held()){
            view.listTop=scrollMove(listBar,scrollTrack(layout(view).list),int(view.rows.size()),kListRows,view.listTop,x,y);
            return;
        }
        if(moveDrag(x,y))return;
        view.hover=hitTest(controls(),x,y);
    }
    Edits mouseUp(int x,int y){
        using namespace chordsgui;
        if(eatRelease){eatRelease=false;return {};}
        if(picker>=0){
            if(menu.bar.held()){menu.barRelease(x,y);syncPopup();return {};}
            if(menu.help&&menu.textHeld){menu.helpRelease(x,y);syncPopup();return {};}
            if(!popup.inside(x,y))return {};
            const int cmd=menu.click(x,y);syncPopup();
            return selectPopup(cmd);
        }
        if(listBar.held()){listBar={};return {};}
        if(rightDown_){rightDown_=false;view.focusCues=false;openContext(hitTest(controls(),x,y),x,y);return {};}
        if(drag.active){finishDrag(x,y);return {};}
        clearDrag();
        const int id=pressed;pressed=-1;view.pressed=-1;
        if(isHoldControl(id)){stopHold();return {};}
        if(id<0||hitTest(controls(),x,y)!=id)return {};
        if(id==C_LIST){
            const int row=listRowAt(view,x,y);
            if(row<0||pressedRow<0||view.selKey!=pressedKey||view.rows[row].header||
               view.rows[row].name!=pressedName||view.rows[row].value!=pressedValue)return {};
        }
        if((id==C_KEEP||id==C_UNDO||id==C_STORE||id==C_BANK_SAVE||(id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells))&&pressedSequence_!=feedback.sequence)return {};
        if((id==C_KEEP||id==C_UNDO||id==C_STORE||id==C_CLEAR_PINS||id==C_MEM_UNDO||id==C_MEM_REDO||id==C_BANK_SAVE||id==C_BANK_APPEND||
            (id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells))&&pressedRevision_!=memoryMeta.revision)return {};
        return click(x,y);
    }
    Edits selectPopup(int cmd){
        using namespace chordsgui;
        if(cmd==kPopClose){
            if(picker==presetSavePicker||picker==presetCopyPicker){
                view.replaceArmed=false;
                openPreset();
            }else dismiss();
            return {};
        }
        if(picker==C_MENU&&!menu.listing)return titleCommand(cmd);
        if(menu.help)return {};
        if(picker==C_PRESET)return presetCommand(cmd);
        if(picker==sketchExportPicker){
            if(cmd==EX_SAVE){
                fileAction_=exportSheet_?FileAction::ExportSheet:FileAction::ExportMidi;
            }else if(cmd==EX_CANCEL)dismiss();
            else if(applyExportCmd(state_.exportPrefs,cmd)){
                projectEdit_=true;
                buildExportMenu();
            }
            return {};
        }
        if(picker==contextPicker&&cmd==SC_ASSIGN_KEY){
            if(contextRevision_!=memoryMeta.revision||view.mode==3||!contextAssign_.valid()||contextAssign_.count>5){dismiss();return {};}
            assignmentPopup(assignmentOctaves(router_.middleC),assignmentOctavePicker);return {};
        }
        if(picker==assignmentOctavePicker&&cmd>=0){
            if(cmd<=10&&contextRevision_==memoryMeta.revision)assignmentPopup(assignmentNotes(cmd,router_.middleC),assignmentNotePicker);
            else dismiss();return {};
        }
        if(picker==assignmentNotePicker&&cmd>=0){
            if(cmd>127||contextRevision_!=memoryMeta.revision||view.mode==3){dismiss();return {};}
            assignmentKey_=cmd;
            if(const auto* old=router_.pins.find(uint8_t(cmd))){

                assignmentPopup(assignmentReplace(noteNameOctave(uint8_t(cmd),router_.middleC),
                    old->name.empty()?noteNamesText(old->notes,old->count,router_.middleC):old->name,
                    itemLabel(contextAssign_,router_.middleC)),assignmentConfirmPicker);return {};
            }
            if(contextRecord_)queueEdit(MemAction::AssignBank,contextRecord_,unsigned(cmd));
            else queueEdit(MemAction::AssignKey,unsigned(cmd),0,toCapture(contextAssign_));dismiss();return {};
        }
        if(picker==assignmentConfirmPicker&&cmd>=0){
            if(cmd==1&&contextRevision_==memoryMeta.revision&&view.mode!=3){
                if(contextRecord_)queueEdit(MemAction::AssignBank,contextRecord_,unsigned(assignmentKey_));
                else queueEdit(MemAction::AssignKey,unsigned(assignmentKey_),0,toCapture(contextAssign_));
            }
            dismiss();return {};
        }
        if(picker==contextPicker&&cmd>=0){auto e=contextAction(cmd);dismiss();return e;}
        if(cmd<0||size_t(cmd)>=codes.size())return {};
        if(picker==presetSavePicker||picker==presetCopyPicker){
            const bool withKey=codes[cmd]==0;
            return finishSharing(picker==presetSavePicker,withKey);
        }
        auto out=choose(picker,codes[cmd]);dismiss();return out;
    }
    Edits popupKey(chordsgui::PopKey key){
        if(picker<0)return {};
        if(menu.panel&&menu.pv.editing&&key==chordsgui::PK_ENTER)return presetCommand(chordsgui::PA_SAVE_ENTER);
        int cmd=menu.key(key);syncPopup();return selectPopup(cmd);
    }
    void popupLetter(int ch){
        if(picker<0)return;
        if(menu.panel&&menu.pv.editing){
            if(chordsgui::presetNameKey(view.presetName,unsigned(ch))){
                view.replaceArmed=view.deleteArmed=false;
                refreshPresetActions();
            }
        }else menu.letter(ch);
        syncPopup();
    }
    Edits wheel(int x,int y,double delta){
        using namespace chordsgui;
        if(delta==0||!std::isfinite(delta))return {};
        if(wheelRest&&((delta>0)!=(wheelRest>0)))wheelRest=0;
        wheelRest+=delta;const int n=int(wheelRest);wheelRest-=n;
        if(!n||listBar.held()||(picker>=0&&menu.bar.held()))return {};
        if(picker>=0){scroll(-3*n);return {};}
        if(dragging()){
            if(drag.active&&sketchArea(x,y)){
                int pg=int(values[24]);const int max=count_?int((count_-1)/8):0;
                pendingPage_=std::clamp(pg-n,0,max);moveDrag(x,y);
            }
            return {};
        }
        const auto cs=controls();const int id=hitTest(cs,x,y);
        if(id<0||!cs[id].enabled)return {};
        if(isBankCell(id)||id==C_BANK_LEFT||id==C_BANK_RIGHT){view.bankPage=unsigned(std::clamp(int(view.bankPage)-n,0,int(view.bankPages)-1));refreshBank();return {};}
        if(id==C_LIST){scroll(-3*n);return {};}
        if(id==C_PRESET){
            const auto presets=chordsgui::presetMenu(presetNames(),state_.presetName);
            const int next=chordsgui::presetWheelStep(presets,n);
            return next<0?Edits{}:loadPreset(presets.order[size_t(next)]);
        }
        if(cs[id].kind!=Kind::Picker)return {};
        // Standalone wheel uses choicesFor/currentChoice, not the grouped
        // scale menu (whose heading rows are only for mouse/keyboard popup use).
        auto choices=choicesFor(id,&router_);
        if(choices.empty())return {};
        const int i=std::clamp(currentChoice(id,router_)-n,0,int(choices.size())-1);
        unsigned code=unsigned(i);
        if(id==C_TARGET&&i){const auto degrees=leadTargetDegrees(router_.map.settings());code=degrees[i-1]+1;}
        return choose(id,code);
    }
    Edits memoryShortcut(MemAction action,bool repeated){
        if(repeated||picker>=0||listBar.held()||pressed>=0||dragging())return {};
        int id=-1;
        switch(action){
            case MemAction::Store:id=chordsgui::C_STORE;break;
            case MemAction::UndoSketch:id=chordsgui::C_MEM_UNDO;break;
            case MemAction::RedoSketch:id=chordsgui::C_MEM_REDO;break;
            default:return {};
        }
        if(!controls()[id].enabled)return {};
        view.clearPinsArmed=false;
        return {{memEditId+unsigned(action),0}};
    }
    enum class FocusKey{Tab,BackTab,Up,Down,Left,Right,PageUp,PageDown,Home,End,Enter,Escape};
    Edits key(FocusKey key,bool repeated=false){
        using namespace chordsgui;
        if(picker>=0||listBar.held()||pressed>=0||dragging()){
            if(key==FocusKey::Escape)cancel();
            return {};
        }
        const auto cs=controls();
        const bool inList=view.focus==C_LIST;
        auto move=[&](int row){
            view.listCursor=row;
            view.listTop=listTopFor(view.listTop,row,int(view.rows.size()));
        };
        if(key!=FocusKey::Escape)view.focusCues=true;
        switch(key){
            case FocusKey::Tab:case FocusKey::BackTab:view.focus=tabNext(cs,view.focus,key==FocusKey::BackTab);break;
            case FocusKey::Up:if(inList)move(listMove(view.rows,view.listCursor,-1));else view.focus=arrowNext(cs,view.focus,0,-1);break;
            case FocusKey::Down:if(inList)move(listMove(view.rows,view.listCursor,1));else view.focus=arrowNext(cs,view.focus,0,1);break;
            case FocusKey::Left:view.focus=arrowNext(cs,view.focus,-1,0);break;
            case FocusKey::Right:view.focus=arrowNext(cs,view.focus,1,0);break;
            case FocusKey::PageUp:if(inList)move(listMove(view.rows,view.listCursor,-(kListRows-1)));break;
            case FocusKey::PageDown:if(inList)move(listMove(view.rows,view.listCursor,kListRows-1));break;
            case FocusKey::Home:if(inList)move(listMove(view.rows,-1,1));break;
            case FocusKey::End:if(inList)move(listMove(view.rows,-1,-1));break;
            case FocusKey::Enter:
                if(repeated||view.focus<0||!cs[view.focus].enabled)return {};
                if(inList)return applyListRow(view.listCursor);
                {auto r=cs[view.focus].r;auto edits=click(r.x+r.w/2,r.y+r.h/2);if(picker>=0){menu.useKeys(true);syncPopup();}return edits;}
            case FocusKey::Escape:cancel();break;
        }
        return {};
    }
    Edits applyListRow(int row){
        using namespace chordsgui;
        if(row<0||row>=int(view.rows.size())||view.rows[row].header)return {};
        view.listCursor=row;
        if(!applyRow(router_,static_cast<uint8_t>(view.selKey),view.rows[row]))return {};
        if(view.mode==2)return {{1,static_cast<unsigned>(mpk225::ChordFamilies::shape(router_.family,router_.shape))},{35,1}};
        const auto degree=mpk225::SmartChordMap::degreeOf(router_.map.settings(),static_cast<uint8_t>(view.selKey));
        mpk225::SmartChordMap::Selection selection{};
        if(!router_.map.select(static_cast<uint8_t>(view.selKey),selection))return {};
        const auto& c=selection.chord;
        return {{10u+degree,1+12*static_cast<unsigned>(c.type)+(c.root+12u-c.bass)%12u}};
    }
    // Immediate activation is retained for keyboard actions/model tests only.
    Edits click(int x,int y){
        using namespace chordsgui;
        if(picker>=0){const int cmd=menu.click(x,y);syncPopup();return selectPopup(cmd);}
        const auto cs=controls();int id=hitTest(cs,x,y);
        if(id<0||!cs[id].enabled)return {};
        if(id!=C_CLEAR_PINS)view.clearPinsArmed=false;
        if(id==C_BANK_TAB||id==C_SKETCH_TAB){stopHold();view.bankView=id==C_BANK_TAB;refreshBank();return {};}
        if(id==C_BANK_LEFT||id==C_BANK_RIGHT){view.bankPage=unsigned(std::clamp(int(view.bankPage)+(id==C_BANK_RIGHT?1:-1),0,int(view.bankPages)-1));refreshBank();return {};}
        if(id==C_BANK_SAVE){saveBank(fromCapture(feedback.last));return {};}
        if(id==C_BANK_APPEND){if(view.bankCanAppend)queueEdit(MemAction::AppendBank,view.bankSelected);return {};}
        if(id==C_KEEP){
            const auto& a=feedback.trail[0];const auto item=fromCapture(a);
            if(item.count>5){refuse("ASSIGNMENT REQUIRES AT MOST FIVE NOTES; SAVE TO BANK OR SKETCH");return {};}
            if(router_.pins.pinned(uint8_t(a.key()))&&!router_.pins.holds(uint8_t(a.key()),item.notes,item.count)){refuse("KEY ALREADY ASSIGNED: RIGHT-CLICK TO REPLACE");return {};}
            if(refuseIfBankFull(item))return {};
            return {{memEditId+unsigned(MemAction::Pin),0}};
        }
        if(id==C_UNDO)return {{memEditId+unsigned(MemAction::UndoPin),0}};
        if(id==C_CLEAR_PINS){
            if(!view.clearPinsArmed){view.clearPinsArmed=true;return {};}
            view.clearPinsArmed=false;return {{memEditId+unsigned(MemAction::ClearPins),0}};
        }
        if(id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells){
            const auto& a=feedback.trail[id-C_TRAIL0];const auto item=fromCapture(a);
            if(item.count>5){refuse("ASSIGNMENT REQUIRES AT MOST FIVE NOTES; SAVE TO BANK OR SKETCH");return {};}
            if(router_.pins.pinned(uint8_t(a.key()))&&!router_.pins.holds(uint8_t(a.key()),item.notes,item.count)){refuse("KEY ALREADY ASSIGNED: RIGHT-CLICK TO REPLACE");return {};}
            if(refuseIfBankFull(item))return {};
            return {{memEditId+unsigned(MemAction::TogglePin),unsigned(id-C_TRAIL0)}};
        }
        if(id==C_STORE){if(refuseIfBankFull(fromCapture(feedback.last)))return {};return {{memEditId+unsigned(MemAction::Store),0}};}
        if(id==C_MEM_UNDO)return {{memEditId+unsigned(MemAction::UndoSketch),0}};
        if(id==C_MEM_REDO)return {{memEditId+unsigned(MemAction::RedoSketch),0}};
        if(id>=C_TILE0&&id<C_TILE0+12){view.selKey=id-C_TILE0;view.listTop=0;update(values,nullptr,true);return {};}
        if(id==C_LIST){

            return applyListRow(listRowAt(view,x,y));
        }
        if(id==C_LOGO){light=!light;view.light=light;return {};}
        if(id==C_PRESET){openPreset();return {};}
        if(id==C_OFF)return {{0,1}};
        if(id==C_SMART)return {{2,1},{22,0},{0,0}};
        if(id==C_FREE)return {{2,0},{22,0},{35,1},{0,0}};
        if(id==C_SKETCH_MODE)return {{22,1},{0,0}};
        if(id==C_RESET_NOTE){
            if(view.mode==2)return {{1,static_cast<unsigned>(mpk225::ChordFamilies::shape(router_.family,0))},{35,1}};
            return {{10u+mpk225::SmartChordMap::degreeOf(router_.map.settings(),static_cast<uint8_t>(view.selKey)),0}};
        }
        if(id==C_RESET_ALL){
            if(view.mode==2)return {{1,static_cast<unsigned>(mpk225::ChordFamilies::shape(mpk225::ChordFamily::Major,0))},{35,1}};
            Edits e;for(unsigned i=10;i<22;++i)e.emplace_back(i,0);return e;
        }
        if(id==C_PANIC){note("PANIC: ALL NOTES OFF");return {{memEditId,0}};}
        if(id==C_MEM_LEFT)return {{24,values[24]-1}};
        if(id==C_MEM_RIGHT)return {{24,values[24]+1}};
        int param=-1;
        switch(id){case C_BASS:param=33;break;case C_LATCH:param=32;break;case C_HUMANIZE:param=31;break;
            case C_SYNC:param=29;break;case C_STRUM:param=25;break;case C_SNAP:param=36;break;}
        if(param>=0)return {{unsigned(param),1-values[param]}};
        if(cs[id].kind==Kind::Picker||id==C_MENU)open(id,cs[id].r);
        return {};
    }
private:
    EditorState localState_{};
    EditorState& state_;
    bool presetApply_=false,projectEdit_=false,paste_=false;
    bool undoPresetSketch_=false,undoPresetFreeVoiced_=false;
    bool exportSheet_=false;
    FileAction fileAction_=FileAction::None;
    std::string undoPresetText_,undoPresetName_,undoEditableName_,afterPresetText_,copy_,notice_,deleteName_;
    ::ChordRouter router_;
    ChordMemory memoryView_;
    const MusicalMemory* loadedMemory_=nullptr;
    uint64_t loadedRevision_=UINT64_MAX,contextRevision_=0;
    int contextIndex_=-1,pendingPage_=-1; MemoryItem contextSuggestion_{},contextAssign_{};Capture contextLast_{};
    const PluginChordBank::State* bankGraph_=nullptr;
    uint32_t contextRecord_=0;bool contextBank_=false;
    MemoryItem pendingBankSave_{};uint64_t pendingBankRevision_=0;
    int contextX_=0,contextY_=0,assignmentKey_=0,contextUnassign_=-1;
    static constexpr int assignmentOctavePicker=10001,assignmentNotePicker=10002,assignmentConfirmPicker=10003;
    bool rightDown_=false;
    std::vector<AuditionCommand> auditionEvents_;
    std::vector<MemoryCommand> memoryEvents_;
    chordsgui::KnobLearn knob_{};
    bool ready_=false;unsigned count_=0;int seenKey_=-1;uint64_t pressedSequence_=0,pressedRevision_=0;
    chordsgui::Rect anchor_{};
    static constexpr int bassPicker=chordsgui::C_COUNT;
    static constexpr int helpPanel=chordsgui::C_COUNT+1;
    static constexpr int presetSavePicker=chordsgui::C_COUNT+2;
    static constexpr int presetCopyPicker=chordsgui::C_COUNT+3;
    static constexpr int sketchExportPicker=chordsgui::C_COUNT+4;
    void note(const std::string& message){notice_=message;view.lastLine=message;refusal_=false;}
    void refuse(const std::string& message){note(message);refusal_=true;}
    bool refusal_=false;
    // Sending a capture the processor must refuse for lack of BANK room would fail silently.
    bool refuseIfBankFull(const MemoryItem& item){
        if(!bankGraph_||!item.valid()||PluginChordBank::hasRoom(*bankGraph_))return false;
        for(const auto& r:bankGraph_->records)if(fromStored(r.item)==item)return false;
        refuse("BANK FULL ("+std::to_string(PluginChordBank::maxRecords)+"): DELETE UNUSED BANK CHORDS FIRST");return true;
    }
    std::vector<std::string> presetNames()const{
        std::vector<std::string> names;
        for(const auto& entry:state_.userPresets)names.push_back(entry.name);
        return names;
    }
    int userPreset(const std::string& name)const{
        const auto wanted=chordsgui::presetmenu_detail::lower(name);
        for(size_t i=0;i<state_.userPresets.size();++i)
            if(chordsgui::presetmenu_detail::lower(state_.userPresets[i].name)==wanted)return int(i);
        return -1;
    }
    void refreshPresetActions(){
        using namespace chordsgui;
        const auto name=sanitizePresetName(view.presetName);
        view.presetExists=!name.empty()&&userPreset(name)>=0;
        view.presetNameOk=!name.empty()&&(view.presetExists||state_.userPresets.size()<EditorState::maxUserPresets);
        view.undoLoad=!undoPresetText_.empty()&&presetText(router_)==afterPresetText_;
        if(view.deleteArmed){
            const auto* selection=menu.selRef();
            if(!selection||selection->builtin||selection->index>=state_.userPresets.size()||
               state_.userPresets[selection->index].name!=deleteName_)view.deleteArmed=false;
        }
        menu.setActs(chordsgui::presetActs(view));
    }
    void openPreset(){
        using namespace chordsgui;
        picker=C_PRESET;
        menu=PopupMenu::presetPanel(presetMenu(presetNames(),state_.presetName),editorArea());
        refreshPresetActions();
        syncPopup();
    }
    void renewPreset(bool follow){
        menu.renew(chordsgui::presetMenu(presetNames(),state_.presetName),chordsgui::presetActs(view),follow);
        refreshPresetActions();
        syncPopup();
    }
    Edits applyPreset(const std::string& text,std::string name,bool init=false,bool undo=false,bool builtin=false){
        using namespace chordsgui;
        auto next=std::make_unique<ChordRouter>(router_);
        PresetReadReport report;
        const unsigned bad=init?initPreset(*next):undo?applyPresetText(text,*next,&report):applyBrowsingPresetText(text,*next,&report);
        if(!report.fatal.empty()||(!init&&!report.understood)||(init&&bad)){
            notice_=report.fatal.empty()?"COULD NOT LOAD PRESET":report.fatal;
            return {};
        }
        const auto before=presetText(router_);
        if(!undo&&(undoPresetText_.empty()||before!=afterPresetText_||init)){
            undoPresetText_=before;
            undoPresetName_=state_.presetName;
            undoEditableName_=view.presetName;
            undoPresetSketch_=values[22]!=0;
            undoPresetFreeVoiced_=values[35]!=0;
        }
        const auto editableName=undo?undoEditableName_:builtin?std::string{}:name;
        if(undo){undoPresetText_.clear();undoPresetName_.clear();undoEditableName_.clear();}
        auto params=values;
        const auto& s=next->map.settings();
        params[1]=unsigned(mpk225::ChordFamilies::shape(next->family,next->shape));
        params[2]=next->mode==ChordPlayMode::Smart;
        params[3]=s.tonic;params[4]=unsigned(s.scale);params[5]=unsigned(s.colour);params[6]=unsigned(s.range);
        params[7]=unsigned(next->style);params[8]=unsigned(next->layout);
        params[9]=s.target==mpk225::kNoLeadTarget?0:unsigned(s.target)+1;
        for(unsigned i=0;i<12;++i){
            const auto c=next->map.choice(uint8_t(i));
            params[10+i]=c.custom?1+12*unsigned(c.type)+c.rootOffset:0;
        }
        params[22]=undo?undoPresetSketch_:next->mode==ChordPlayMode::Sketch;
        params[25]=next->strum;params[26]=unsigned(next->strumDir);params[27]=unsigned(next->strumLength);
        params[30]=next->strumRate;params[31]=next->humanize;params[32]=next->latch;params[33]=next->bassNote;
        params[35]=undo?undoPresetFreeVoiced_:1;params[36]=next->snap;
        Edits edits;
        for(unsigned i=0;i<params.size();++i)if(values[i]!=params[i])edits.emplace_back(i,params[i]);
        state_.presetName=name;state_.tuning=next->tuning;
        view.preset=name;view.presetName=editableName;
        afterPresetText_=presetText(*next);
        note((name.empty()?"DEFAULT CHORD SETTINGS":"PRESET: "+name)+
             (bad?" ("+std::to_string(bad)+" UNRECOGNIZED LINES)":""));
        presetApply_=true;projectEdit_=true;
        return edits;
    }
    Edits loadPreset(const chordsgui::PresetRef& ref){
        if(ref.builtin){
            const auto& p=chordsgui::kBuiltinPresets[ref.index];
            return applyPreset(p.text,p.name,false,false,true);
        }
        const auto& p=state_.userPresets[ref.index];
        return applyPreset(p.text,p.name);
    }
    Edits finishSharing(bool saving,bool withKey){
        using namespace chordsgui;
        const auto name=sanitizePresetName(view.presetName);
        if(saving){
            const auto text=versionedPresetText(router_,withKey);
            const int index=userPreset(name);
            if(!name.empty()&&index>=0)state_.userPresets[size_t(index)]={name,text};
            else if(!name.empty()&&state_.userPresets.size()<EditorState::maxUserPresets)state_.userPresets.push_back({name,text});
            state_.presetName=name;view.preset=name;
            notice_="SAVED PRESET: "+name;
            projectEdit_=true;
        }else{
            copy_=sharedPresetText(router_,name.empty()?state_.presetName:name,withKey);
            notice_="PRESET TEXT COPIED";
        }
        view.replaceArmed=false;
        openPreset();
        return {};
    }
    Edits presetCommand(int cmd){
        using namespace chordsgui;
        if(cmd==kPopNone){refreshPresetActions();syncPopup();return {};}
        if(cmd!=PA_DELETE)view.deleteArmed=false;
        if(cmd!=PA_SAVE&&cmd!=PA_SAVE_ENTER)view.replaceArmed=false;
        if(cmd==PA_NAME){
            menu.setEditing(true);
        }else if(cmd==PA_SAVE||cmd==PA_SAVE_ENTER||cmd==PA_COPY_TEXT){
            const bool saving=cmd!=PA_COPY_TEXT;
            if(saving&&!view.presetNameOk){notice_="TYPE A PRESET NAME FIRST";return {};}
            if(saving&&view.presetExists&&!view.replaceArmed){
                view.replaceArmed=true;
            }else{
                const int cell=menu.find(PZ_ACTS,saving?1:4);
                if(cell<0)return {};
                anchor_=menu.p.cells[size_t(cell)].r;
                items=presetSaveChoices(values[3]);codes={0,1};current=0;
                picker=saving?presetSavePicker:presetCopyPicker;
                buildPopup();return {};
            }
        }else if(cmd==PA_PASTE_TEXT){
            paste_=true;
        }else if(cmd==PA_DELETE){
            const auto* ref=menu.selRef();
            if(!ref||ref->builtin)return {};
            const auto name=state_.userPresets[ref->index].name;
            if(view.deleteArmed&&deleteName_==name){
                state_.userPresets.erase(state_.userPresets.begin()+ref->index);
                if(state_.presetName==name){state_.presetName.clear();view.preset.clear();}
                view.deleteArmed=false;
                projectEdit_=true;notice_="DELETED PRESET: "+name;
                renewPreset(false);return {};
            }
            deleteName_=name;view.deleteArmed=true;
        }else if(cmd==PA_INIT||cmd==PA_UNDO_LOAD){
            if(cmd==PA_UNDO_LOAD&&!view.undoLoad)return {};
            Edits edits=cmd==PA_INIT?applyPreset({}, {},true):applyPreset(undoPresetText_,undoPresetName_,false,true);
            renewPreset(true);
            return edits;
        }else if(cmd>=0&&size_t(cmd)<menu.menu.order.size()){
            const bool close=menu.pickedByKey;
            auto edits=loadPreset(menu.menu.order[size_t(cmd)]);
            if(close)dismiss();else renewPreset(true);
            return edits;
        }
        refreshPresetActions();syncPopup();
        return {};
    }
public:
    void importPreset(const std::string& text){
        using namespace chordsgui;
        PresetReadReport report;
        if(!validateSharedPreset(text,report)){
            notice_=report.fatal.empty()?"CLIPBOARD NEEDS VALID PRESET TEXT":report.fatal;
            return;
        }
        if(state_.userPresets.size()>=EditorState::maxUserPresets){notice_="USER PRESETS ARE FULL";return;}
        const auto name=importedPresetName(sharedPresetName(text),presetNames());
        if(name.empty())return;
        state_.userPresets.push_back({name,text});
        projectEdit_=true;notice_="IMPORTED INTO USER: "+name;
        if(picker==chordsgui::C_PRESET){renewPreset(false);menu.choose(0);syncPopup();}
    }
private:
    chordsgui::Rect editorArea()const{
        return {0,0,chordsgui::kW,chordsgui::viewH(view)};
    }
    void buildTitleMenu(){
        using namespace chordsgui;
        Popup p;
        PopRows r{p,colX(6),kHeadH+1+kGap,colsW(6)};
        titleMenuViewRows(r,view);
        r.label("SKETCH");
        r.cell(0,3,Kind::Toggle,"WRAP AT THE ENDS",MC_MEM_WRAP,state_.sketchWrap);
        r.cell(3,3,Kind::Button,"CLEAR SKETCH",MC_MEM_CLEAR,false,view.memAny);
        r.next();
        r.cell(0,3,Kind::Button,"EXPORT SKETCH .MID",MC_EXPORT_MID,false,view.memAny);
        r.cell(3,3,Kind::Button,"EXPORT SKETCH SHEET",MC_EXPORT_SHEET,false,view.memAny);
        r.next();
        r.label("MIDI");
        r.picker(0,3,"BASS CH",sendChannelValue(values[34]),MC_BASS_CH);
        r.boxed(3,3,"TEMPO","HOST");
        r.next();
        r.cell(0,3,Kind::Button,"LOAD .SCL...",MC_LOAD_SCL,false);
        r.cell(3,3,Kind::Button,"SAVE .SCL",MC_SAVE_SCL,false,state_.tuning.any());
        r.next();
        r.cell(0,3,Kind::Button,"HELP",MC_HELP,false);
        r.next();
        r.close(kHeadH);
        picker=C_MENU;
        menu=PopupMenu::flat(std::move(p));
        syncPopup();
    }
    void buildExportMenu(){
        picker=sketchExportPicker;
        menu=chordsgui::PopupMenu::flat(chordsgui::exportPopup(state_.exportPrefs,exportSheet_));
        syncPopup();
    }
    Edits titleCommand(int cmd){
        using namespace chordsgui;
        if(cmd==MC_CONTROL_COLOURS){
            state_.controlColours=!state_.controlColours;view.controlColours=state_.controlColours;
            projectEdit_=true;buildTitleMenu();
        }else if(cmd==MC_DARK||cmd==MC_LIGHT){
            const bool keys=menu.byKeys;
            light=cmd==MC_LIGHT;
            view.light=light;
            buildTitleMenu();
            menu.useKeys(keys);
            for(size_t i=0;i<menu.p.info.size();++i)
                if(menu.p.info[i].cmd==cmd)menu.p.cursor=int(i);
            syncPopup();
        }else if(cmd==MC_MEM_WRAP){
            state_.sketchWrap=!state_.sketchWrap;
            memoryView_.setWrap(state_.sketchWrap);
            projectEdit_=true;
            buildTitleMenu();
        }else if(cmd==MC_MEM_CLEAR){
            stopHold();
            queueEdit(MemAction::ClearSketch);
            dismiss();
        }else if(cmd==MC_EXPORT_MID||cmd==MC_EXPORT_SHEET){
            exportSheet_=cmd==MC_EXPORT_SHEET;
            buildExportMenu();
        }else if(cmd==MC_LOAD_SCL||cmd==MC_SAVE_SCL){
            fileAction_=cmd==MC_LOAD_SCL?FileAction::LoadTuning:FileAction::SaveTuning;
            dismiss();
        }else if(cmd>=MC_ZOOM0&&cmd<MC_ZOOM0+kZoomCount){
            requestedZoom=cmd-MC_ZOOM0;
            dismiss();
        }else if(cmd==MC_BASS_CH){
            const auto it=std::find_if(menu.p.info.begin(),menu.p.info.end(),[cmd](const PopInfo& info){return info.cmd==cmd;});
            if(it==menu.p.info.end())return {};
            const bool keys=menu.byKeys;
            anchor_=menu.p.cells[size_t(it-menu.p.info.begin())].r;
            items=channelChoices(true);
            codes.resize(items.size());
            for(unsigned i=0;i<codes.size();++i)codes[i]=i;
            current=int(values[34]);
            picker=bassPicker;
            buildPopup();
            menu.useKeys(keys);
            syncPopup();
        }else if(cmd==MC_HELP){
            const bool keys=menu.byKeys;
            picker=helpPanel;
            menu=PopupMenu::helpWindow(view.mode==3?leiahelp::H_SKETCH:leiahelp::H_START,editorArea(),pluginHelp);
            menu.useKeys(keys);
            syncPopup();
        }
        return {};
    }
    void buildPopup(){
        using namespace chordsgui;
        menu=PopupMenu::dropDown(items,current,anchor_,editorArea());
        syncPopup();
    }
    void open(int id,chordsgui::Rect anchor){
        using namespace chordsgui;
        items.clear();codes.clear();anchor_=anchor;picker=id;current=-1;first=0;
        if(id==C_MENU){buildTitleMenu();return;}
        if(id==C_SCALE){
            items=scaleMenuItems();for(unsigned i=0;i<items.size();++i){const int n=scaleMenuModeAt(i);codes.push_back(n<0?UINT32_MAX:unsigned(n));}
            current=scaleMenuRow(values[4]);
        }else if(id==C_TARGET){
            items=choicesFor(id,&router_);codes.push_back(0);
            for(unsigned d:leadTargetDegrees(router_.map.settings()))codes.push_back(d+1);
            current=currentChoice(id,router_);
        }else if(id==C_STRUM_RATE){
            items=choicesFor(id,&router_);current=currentChoice(id,router_);
            for(unsigned i=0;i<items.size();++i)codes.push_back(i);
        }else{
            items=choicesFor(id,&router_);current=currentChoice(id,router_);
            for(unsigned i=0;i<items.size();++i)codes.push_back(i);
        }
        if(items.empty()){dismiss();return;}
        buildPopup();

    }
    Edits choose(int id,unsigned code){
        using namespace chordsgui;
        if(code==UINT32_MAX)return {};
        switch(id){
            case bassPicker:return {{34,code}};
            case C_KEY:return {{3,code}};case C_SCALE:return {{4,code}};
            case C_LAYOUT:return {{view.mode==3?23u:8u,code}};
            case C_COLOUR:return {{5,code}};case C_RANGE:return {{6,code}};
            case C_VOICING:return {{7,code},{35,1}};
            case C_TARGET:return {{9,code}};
            case C_FAMILY:return {{1,static_cast<unsigned>(mpk225::ChordFamilies::shape(static_cast<mpk225::ChordFamily>(code),0))},{35,1}};
            case C_STRUM_LENGTH:return {{27,code}};case C_STRUM_DIR:return {{26,code}};
            case C_STRUM_RATE:return {{values[29]?30u:28u,code}};
            default:return {};
        }
    }
};
}
