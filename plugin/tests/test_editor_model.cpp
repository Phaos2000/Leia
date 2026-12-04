#include "EditorModel.h"
#include "BankMemoryEdits.h"
#include "EditorClipboard.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
using namespace leia::plugin;
using namespace chordsgui;
static void ck(bool b,int l){if(!b){std::fprintf(stderr,"FAIL %d\n",l);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
int main(int argc,char** argv){
    useMetrics(0);
    auto checkRender=[](EditorModel& m){
        Canvas reference(kW,viewH(m.view)),actual;
        chordsgui::render(m.view,reference);
        const auto cs=m.controls(),original=chordsgui::controls(m.view);
        for(const auto& ctl:cs)if(ctl.visible&&(ctl.id==C_NEVER_SEND||(!ctl.enabled&&original[ctl.id].enabled)))drawControl(reference,ctl,m.view);
        if(m.picker>=0)drawPopup(reference,m.popup);
        m.renderInto(actual);CHECK(actual.px==reference.px);
    };
    {
        EditorModel demo;
        for(int size=0;size<kMetricsCount;++size){
            useMetrics(size);
            for(int state=0;state<kDemoCount;++state)for(int flags=0;flags<16;++flags){
                buildDemo(state,(flags&1)!=0,demo.view);
                demo.view.labelsInside=(flags&2)!=0;demo.view.controlColours=(flags&4)!=0;
                demo.memoryMeta.revision=(flags&8)!=0?1u:0u;
                checkRender(demo);
            }
        }
        useMetrics(0);
    }
    {
        EditorModel suggestions;
        MemoryEdits backend;
        MusicalMemory saved;
        suggestions.memoryMeta=backend.meta();
        buildDemo(8,false,suggestions.view);
        CHECK(suggestions.view.fitSet[0]&&suggestions.view.fitSet[1]);
        const auto original=suggestions.view.fitItem[0];
        const auto other=suggestions.view.fitItem[1];
        CHECK(original.valid()&&other.valid()&&original!=other);
        const auto r=suggestions.controls()[C_FIT0].r;
        const int x=r.x+r.w/2,y=r.y+r.h/2;
        suggestions.mouseDown(x,y,false);
        CHECK(suggestions.mouseUp(x,y).empty()&&suggestions.picker==EditorModel::contextPicker);
        CHECK(suggestions.takeAuditions().empty()&&suggestions.takeMemoryEdits().empty());
        suggestions.view.fitItem[0]=other;
        CHECK(suggestions.selectPopup(SC_ADD_SUGGESTION).empty());
        auto edits=suggestions.takeMemoryEdits();
        CHECK(edits.size()==1&&edits[0].action==uint64_t(MemAction::Store));
        CHECK(backend.apply(saved,edits[0])&&saved.size==1&&backend.meta().cursor==1);
        CHECK(saved.sketch[0].count==original.count);
        for(unsigned i=0;i<original.count;i++){
            CHECK(saved.sketch[0].notes[i]==original.notes[i]);
            CHECK(saved.sketch[0].velocity[i]==original.velocity[i]);
        }
        CHECK(suggestions.takeAuditions().empty());
        CHECK(backend.apply(saved,{backend.meta().revision,uint64_t(MemAction::UndoSketch),0,0,{}})&&saved.size==0);
        CHECK(backend.apply(saved,{backend.meta().revision,uint64_t(MemAction::RedoSketch),0,0,{}})&&saved.size==1);
        suggestions.memoryMeta=backend.meta();
        CHECK(suggestions.openContext(C_FIT0,x,y,true));
        suggestions.memoryMeta.revision++;
        suggestions.selectPopup(SC_ADD_SUGGESTION);
        CHECK(suggestions.takeMemoryEdits().empty());
        suggestions.memoryMeta=backend.meta();
        CHECK(suggestions.openContext(C_FIT0,x,y,true));
        suggestions.dismiss();
        CHECK(suggestions.takeMemoryEdits().empty());
        suggestions.view.fitSet[0]=false;
        CHECK(!suggestions.openContext(C_FIT0,x,y,true));
        // Exact-key assignment uses the captured candidate, not the changing cell.
        suggestions.view.fitSet[0]=true;suggestions.view.fitItem[0]=original;
        suggestions.view.mode=1;suggestions.memoryMeta=backend.meta();
        CHECK(original.count<=5&&suggestions.openContext(C_FIT0,x,y,true));
        suggestions.selectPopup(SC_ASSIGN_KEY);
        suggestions.selectPopup(10);
        suggestions.view.fitItem[0]=other;
        suggestions.selectPopup(127);
        edits=suggestions.takeMemoryEdits();
        CHECK(edits.size()==1&&edits[0].action==uint64_t(MemAction::AssignKey)&&edits[0].index==127);
        CHECK(backend.apply(saved,edits[0])&&saved.pins[127].count==original.count&&saved.size==1);
        for(unsigned i=0;i<original.count;++i)CHECK(saved.pins[127].notes[i]==original.notes[i]);
        CHECK(suggestions.takeAuditions().empty());
        // Occupied destinations require confirmation and cancel is silent.
        suggestions.memoryMeta=backend.meta();
        EditorModel::Values params{};params[2]=1;params[5]=1;params[6]=1;params[23]=startIndex(60);params[30]=24;params[34]=16;
        suggestions.update(params,&saved,true);
        suggestions.view.mode=1;suggestions.view.fitSet[0]=true;suggestions.view.fitItem[0]=other;
        CHECK(other.count<=5&&suggestions.openContext(C_FIT0,x,y,true));
        suggestions.selectPopup(SC_ASSIGN_KEY);suggestions.selectPopup(10);suggestions.selectPopup(127);
        CHECK(suggestions.takeMemoryEdits().empty());
        suggestions.selectPopup(0);CHECK(suggestions.takeMemoryEdits().empty());
        CHECK(suggestions.openContext(C_FIT0,x,y,true));
        suggestions.selectPopup(SC_ASSIGN_KEY);suggestions.selectPopup(10);suggestions.selectPopup(127);
        suggestions.selectPopup(1);edits=suggestions.takeMemoryEdits();
        CHECK(edits.size()==1&&backend.apply(saved,edits[0])&&saved.size==1);
        CHECK(saved.pins[127].count==other.count);
        CHECK(backend.apply(saved,{backend.meta().revision,uint64_t(MemAction::UnassignKey),127,0,edits[0].capture}));
        CHECK(!saved.pins[127].count&&saved.size==1);
        CHECK(backend.apply(saved,{backend.meta().revision,uint64_t(MemAction::UndoPin),127,0,{}})&&saved.pins[127].count==other.count);
        CHECK(suggestions.takeAuditions().empty());
        suggestions.memoryMeta=backend.meta();
        CHECK(suggestions.openContext(C_FIT0,x,y,true));
        suggestions.selectPopup(SC_ASSIGN_KEY);suggestions.selectPopup(5);
        ++suggestions.memoryMeta.revision;
        suggestions.selectPopup(60);
        CHECK(suggestions.takeMemoryEdits().empty());
        const auto exact=assignmentNotes(10,4);
        CHECK(exact.cells.size()==8&&exact.info.back().cmd==127);
        const auto full=suggestionCellPopup("Cmaj7",true);
        CHECK(full.cells.size()==1&&!full.cells[0].enabled);
        std::puts("PASS: TRY NEXT context mouse/keyboard, captured exact chord, no audition, undo/redo, stale revision, cancel, disabled full menu");
    }
    {
        EditorModel bankUi;
        BankMemoryEdits backend;
        auto memory=std::make_unique<MusicalMemory>();
        EditorModel::Values params{};params[2]=1;params[5]=1;params[6]=1;params[23]=startIndex(60);params[30]=24;params[34]=16;
        for(unsigned n=0;n<10;++n){
            const auto item=makeMemoryNote(uint8_t(60+n),uint8_t(90+n));
            CHECK(backend.apply(*memory,{backend.meta().revision,uint64_t(MemAction::SaveBank),0,0,EditorModel::toCapture(item)}));
        }
        auto sync=[&]{bankUi.memoryMeta=backend.meta();bankUi.update(params,memory.get(),true,&backend.bank().state());};
        auto click=[&](int id){const auto c=bankUi.controls()[id];return bankUi.click(c.r.x+c.r.w/2,c.r.y+c.r.h/2);};
        sync();
        CHECK(bankUi.view.bankAvailable&&!bankUi.view.bankView&&bankUi.view.bankPages==2);
        const int height=viewH(bankUi.view);
        CHECK(click(C_BANK_TAB).empty()&&bankUi.view.bankView&&bankUi.controls()[C_BANK0].visible&&!bankUi.controls()[C_MEM0].visible);
        CHECK(viewH(bankUi.view)==height&&params[24]==0&&bankUi.takeAuditions().empty()&&bankUi.takeMemoryEdits().empty());
        CHECK(click(C_BANK_RIGHT).empty()&&bankUi.view.bankPage==1&&bankUi.values[24]==0);
        const auto stable=bankUi.view.bankId[0];CHECK(stable&&bankUi.view.bankItem[0].notes[0]==68);
        const auto rect=bankUi.controls()[C_BANK0].r;
        const int x=rect.x+rect.w/2,y=rect.y+rect.h/2;
        bankUi.mouseDown(x,y,true);bankUi.mouseUp(x,y);
        auto auditions=bankUi.takeAuditions();
        CHECK(auditions.size()==2&&auditions[0].index==0&&auditions[0].capture.note(0)==68&&bankUi.view.bankSelected==stable);
        CHECK(backend.meta().cursor==0&&bankUi.takeMemoryEdits().empty());
        CHECK(click(C_BANK_APPEND).empty());
        auto edits=bankUi.takeMemoryEdits();
        CHECK(edits.size()==1&&edits[0].action==uint64_t(MemAction::AppendBank)&&edits[0].index==stable);
        CHECK(backend.apply(*memory,edits[0])&&backend.bank().state().steps.back().record==stable);
        CHECK(bankUi.takeAuditions().empty());sync();
        CHECK(bankUi.view.bankSteps[0]==1&&!bankUi.view.fitHasPlayed);
        CHECK(bankUi.openContext(C_BANK0,x,y,true));bankUi.selectPopup(SC_ASSIGN_KEY);bankUi.selectPopup(5);bankUi.selectPopup(60);
        edits=bankUi.takeMemoryEdits();
        CHECK(edits.size()==1&&edits[0].action==uint64_t(MemAction::AssignBank)&&edits[0].index==stable&&edits[0].destination==60);
        CHECK(backend.apply(*memory,edits[0])&&backend.bank().state().keys[60]==stable);sync();
        CHECK(bankUi.view.bankKeys[0]==1);
        CHECK(bankUi.openContext(C_BANK0,x,y,true));bankUi.selectPopup(SC_EXPLORE);CHECK(bankUi.view.fitHasPlayed&&bankUi.view.fitPlayed.notes[0]==68&&bankUi.takeMemoryEdits().empty());
        CHECK(bankUi.openContext(C_BANK0,x,y,true));++bankUi.memoryMeta.revision;bankUi.selectPopup(SC_ADD_SUGGESTION);CHECK(bankUi.takeMemoryEdits().empty());sync();
        CHECK(click(C_SKETCH_TAB).empty()&&!bankUi.view.bankView&&bankUi.controls()[C_MEM0].visible&&bankUi.view.bankPage==1);
        CHECK(bankUi.view.fitPlayed.notes[0]==68&&viewH(bankUi.view)==height&&bankUi.takeAuditions().empty());
        // Right-click captures exact per-note velocities and freezes the insert/replace source at menu opening.
        const uint8_t pn[]={60,64,67},pv[]={42,89,105};
        const auto performance=Capture::make(60,0,60,0,0,0,0,pn,pv,3,"C");
        bankUi.feedback.trail[0]=performance;bankUi.feedback.last=performance;
        CHECK(bankUi.sourceItem(C_TRAIL0,-1)==EditorModel::fromCapture(performance));
        CHECK(bankUi.openContext(C_MEM0,x,y,true));bankUi.feedback.last=EditorModel::toCapture(makeMemoryNote(80,90));
        bankUi.selectPopup(SC_REPLACE);edits=bankUi.takeMemoryEdits();
        CHECK(edits.size()==1&&edits[0].action==uint64_t(MemAction::Replace)&&EditorModel::fromCapture(edits[0].capture)==EditorModel::fromCapture(performance));
        for(int size=0;size<kMetricsCount;++size){
            useMetrics(size);bankUi.view.bankView=true;
            const auto cs=bankUi.controls();
            for(size_t i=0;i<cs.size();++i)for(size_t j=i+1;j<cs.size();++j)if(cs[i].visible&&cs[j].visible){
                const auto a=cs[i].r,b=cs[j].r;
                CHECK(!(a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h));
            }
            checkRender(bankUi);
        }
        useMetrics(0);
        std::puts("PASS: shared Bank view geometry, paging, identity, silent append and assignment, context revision, exploration, held audition");
    }
    EditorModel model;
    EditorModel::Values p{};
    p[2]=1;p[5]=1;p[6]=1;p[23]=startIndex(60);p[30]=24;p[34]=16;
    auto memory=std::make_unique<MusicalMemory>();
    memory->resizeSketch(2);memory->sketch[0].count=1;memory->sketch[0].notes[0]=60;memory->sketch[0].velocity[0]=100;
    memory->sketch[1]=memory->sketch[0];memory->sketch[1].notes[0]=64;
    CHECK(model.update(p,memory.get(),true));
    auto apply=[&](const EditorModel::Edits& edits){
        for(auto [id,value]:edits){CHECK(id>=1000||value<=EditorModel::maximum(id));if(id<37)p[id]=value;}
        model.update(p,memory.get(),true);
    };
    auto click=[&](int id){
        const auto ctl=model.controls()[id];return model.click(ctl.r.x+ctl.r.w/2,ctl.r.y+ctl.r.h/2);
    };
    auto select=[&](int id,unsigned code){
        CHECK(click(id).empty());CHECK(model.picker==id);
        auto it=std::find(model.codes.begin(),model.codes.end(),code);CHECK(it!=model.codes.end());
        int row=int(it-model.codes.begin());model.scroll(row-model.first);
        for(unsigned i=0;i<model.popup.info.size();++i)if(model.popup.info[i].cmd==row){
            auto r=model.popup.cells[i].r;auto edits=model.click(r.x+r.w/2,r.y+r.h/2);CHECK(model.picker==-1);apply(edits);return;
        }
        CHECK(false);
    };
    CHECK(model.view.mode==1&&model.view.memSet[0]&&model.view.memSet[1]);
    CHECK(!model.controls()[C_INPUT].enabled&&model.controls()[C_PRESET].enabled);
    select(C_KEY,2);CHECK(p[3]==2);
    select(C_SCALE,5);CHECK(p[4]==5);
    select(C_VOICING,5);CHECK(p[7]==5&&p[35]==1);
    select(C_LAYOUT,1);CHECK(p[8]==1);
    apply(click(C_BASS));CHECK(p[33]==1);
    apply(click(C_STRUM));CHECK(p[25]==1);
    select(C_STRUM_RATE,8);CHECK(p[28]==8);
    apply(click(C_SYNC));CHECK(p[29]==1);select(C_STRUM_RATE,26);CHECK(p[30]==26);
    CHECK(click(C_TILE0+2).empty()&&model.view.selKey==2);
    const auto lay=layout(model.view);auto row=model.view.listCursor;
    CHECK(row>=0);model.view.listTop=listTopFor(0,row,int(model.view.rows.size()));
    auto r=model.click(lay.list.x+12,lay.listRow0+(row-model.view.listTop)*kListRowH+2);
    CHECK(r.size()==1&&r[0].first>=10&&r[0].first<22);apply(r);
    apply(click(C_RESET_NOTE));CHECK(p[r[0].first]==0);
    apply(click(C_FREE));CHECK(model.view.mode==2&&p[35]==1);
    select(C_FAMILY,4);CHECK(mpk225::ChordFamilies::familyOf(static_cast<mpk225::ChordType>(p[1]))==mpk225::ChordFamily::Sus);
    apply(click(C_SNAP));CHECK(p[36]==1);
    apply(click(C_SKETCH_MODE));CHECK(model.view.mode==3&&!model.controls()[C_STRUM].enabled);
    select(C_LAYOUT,36);CHECK(p[23]==36);
    apply(click(C_OFF));CHECK(model.view.mode==0);
    apply(click(C_SMART));CHECK(model.view.mode==1&&p[22]==0&&!p[0]);
    CHECK(click(C_MENU).empty()&&model.picker==C_MENU);
    CHECK(model.selectPopup(MC_LIGHT).empty()&&model.view.light&&model.picker==C_MENU);
    CHECK(model.selectPopup(MC_ZOOM0+2).empty()&&model.requestedZoom==2&&model.picker==-1);
    // Use actual production gesture state (no direct click shortcut).
    auto centre=[&](int id){auto r=model.controls()[id].r;return std::pair<int,int>{r.x+r.w/2,r.y+r.h/2};};
    auto [bx,by]=centre(C_OFF);
    model.mouseDown(bx,by);CHECK(model.view.pressed==C_OFF&&!p[0]);
    model.mouseMove(-10,-10);CHECK(model.mouseUp(-10,-10).empty());
    CHECK(!p[0]&&model.view.pressed==-1);
    model.mouseDown(bx,by);model.cancel();CHECK(model.mouseUp(bx,by).empty());
    model.mouseDown(bx,by);CHECK(!p[0]);apply(model.mouseUp(bx,by));CHECK(p[0]);
    auto [sx,sy]=centre(C_SMART);
    model.mouseDown(sx,sy);apply(model.mouseUp(sx,sy));CHECK(!p[0]&&p[2]);
    auto [kx,ky]=centre(C_SCALE);
    model.mouseDown(kx,ky);CHECK(model.picker==-1);
    CHECK(model.mouseUp(kx,ky).empty());CHECK(model.picker==C_SCALE);checkRender(model);
    // Compare actual dropdown interaction against the exact standalone model.
    auto reference=PopupMenu::dropDown(model.items,model.current,model.controls()[C_SCALE].r,{0,0,kW,viewH(model.view)});
    CHECK(model.first==reference.first&&model.menu.lit==reference.lit);
    CHECK(model.popup.track.h>0&&model.popup.listTotal>model.popup.listShown);
    const auto t=model.popup.track;
    auto thumb=scrollThumb(t,model.popup.listTotal,model.popup.listShown,model.first);
    const int tx=thumb.x+thumb.w/2,ty=thumb.y+thumb.h-1;
    auto compare=[&]{CHECK(model.first==reference.first&&model.menu.lit==reference.lit&&model.popup.hot==reference.p.hot);};
    model.mouseDown(tx,ty);CHECK(reference.barPress(tx,ty));compare();
    const auto initial=model.first;
    model.mouseMove(tx,ty);reference.barMove(tx,ty);compare();CHECK(model.first==initial);
    for(int y:{ty+17,t.y+t.h+150,t.y-150,ty}){
        model.mouseMove(tx-100,y);reference.barMove(tx-100,y);compare();
    }
    CHECK(model.mouseUp(tx,ty).empty());reference.barRelease(tx,ty);compare();CHECK(model.picker==C_SCALE);checkRender(model);
    // Track click pages immediately, then repeats at the same grab position.
    model.scroll(-1000);reference.wheel(-1000);compare();
    model.mouseDown(tx,t.y+t.h-1);CHECK(reference.barPress(tx,t.y+t.h-1));compare();CHECK(model.paging());
    for(int i=0;i<10;++i){model.repeatScroll();reference.barRepeat();compare();}
    const int stopped=model.first;
    model.mouseMove(tx-100,t.y+t.h-1);reference.barMove(tx-100,t.y+t.h-1);
    model.repeatScroll();reference.barRepeat();compare();CHECK(model.first==stopped);
    CHECK(model.mouseUp(tx-100,t.y+t.h-1).empty());reference.barRelease(tx-100,t.y+t.h-1);compare();
    CHECK(!model.paging()&&model.picker==C_SCALE);
    // Keyboard focus, separators, type-to-select, and wheel fraction retention.
    for(auto k:{PK_HOME,PK_DOWN,PK_PGDN,PK_END,PK_UP,PK_PGUP}){
        CHECK(model.popupKey(k).empty());CHECK(reference.key(k)==kPopNone);compare();
    }
    model.popupLetter('M');reference.letter('M');compare();
    model.scroll(-1000);reference.wheel(-1000);compare();
    for(int i=0;i<3;++i){CHECK(model.wheel(tx,ty,-.25).empty());compare();}
    CHECK(model.wheel(tx,ty,-.25).empty());reference.wheel(3);compare();
    const int picked=reference.lit;
    auto edits=model.popupKey(PK_ENTER);CHECK(model.picker==-1);
    CHECK(edits.size()==1&&edits[0].first==4&&edits[0].second==unsigned(scaleMenuModeAt(picked)));apply(edits);
    model.mouseDown(kx,ky);model.mouseUp(kx,ky);CHECK(model.picker==C_SCALE);checkRender(model);
    // Clicking outside closes the popup and consumes the release rather
    // than activating the underlying OFF control.
    model.mouseDown(bx,by);
    if(model.picker>=0){model.cancel();model.mouseDown(kx,ky);model.mouseUp(kx,ky);model.mouseDown(-1,-1);}
    CHECK(model.picker==-1&&model.mouseUp(bx,by).empty()&&!p[0]);
    // List scrollbar uses same shared primitives. Focus/cursor stay put,
    // including a GUI refresh while the cursor is outside the viewport.
    p[4]=0;p[6]=2;model.update(p,memory.get(),true);
    CHECK(int(model.view.rows.size())>kListRows);
    auto track=scrollTrack(layout(model.view).list);
    model.view.listTop=0;model.view.focusCues=true;
    const int cursor=model.view.listCursor,focus=model.view.focus;
    thumb=scrollThumb(track,int(model.view.rows.size()),kListRows,0);
    int x=thumb.x+thumb.w/2,y=thumb.y+thumb.h-1;
    ScrollHold hold{};int expected=scrollPress(hold,track,int(model.view.rows.size()),kListRows,0,x,y);
    model.mouseDown(x,y);CHECK(model.listBar.held()&&model.view.listTop==expected);
    for(int dest:{y,y+21,track.y+track.h+100,track.y-100}){
        expected=scrollMove(hold,track,int(model.view.rows.size()),kListRows,expected,x-40,dest);
        model.mouseMove(x-40,dest);CHECK(model.view.listTop==expected);
        CHECK(model.view.focusCues&&model.view.listCursor==cursor&&model.view.focus==focus);
    }
    CHECK(model.mouseUp(x-40,track.y-100).empty()&&!model.listBar.held());
    model.view.listTop=int(model.view.rows.size())-kListRows;
    const int top=model.view.listTop;model.update(p,memory.get(),true);CHECK(model.view.listTop==top);
    model.mouseDown(track.x+1,track.y);CHECK(model.listBar.paging());
    model.cancel();CHECK(!model.listBar.held()&&model.mouseUp(bx,by).empty());
    std::puts("PASS: standalone dropdown differential, release timing, outside dismissal, thumb drag/clamping, track paging, keyboard selection, fractional wheel and refresh retention");
    // Main-window keyboard focus and row navigation use the same algorithms.
    using K=EditorModel::FocusKey;
    model.view.focus=C_LIST;model.view.focusCues=false;
    CHECK(model.key(K::Home).empty());CHECK(model.view.focusCues);
    CHECK(model.view.listCursor==listMove(model.view.rows,-1,1));
    const auto firstChoice=model.view.listCursor;
    CHECK(model.key(K::Down).empty());
    CHECK(model.view.listCursor==listMove(model.view.rows,firstChoice,1));
    const auto cursorBeforeRefresh=model.view.listCursor;
    p[31]=1-p[31];model.update(p,memory.get(),true);
    CHECK(model.view.listCursor==cursorBeforeRefresh);
    CHECK(model.key(K::End).empty());CHECK(model.view.listCursor==listMove(model.view.rows,-1,-1));
    CHECK(model.key(K::Enter,true).empty());auto byKey=model.key(K::Enter);CHECK(!byKey.empty());apply(byKey);
    const int tabExpected=tabNext(model.controls(),model.view.focus,false);
    CHECK(model.key(K::Tab).empty()&&model.view.focus==tabExpected);
    const int arrowExpected=arrowNext(model.controls(),model.view.focus,0,-1);
    CHECK(model.key(K::Up).empty()&&model.view.focus==arrowExpected);
    // Main picker wheel obeys the standalone ungrouped scale enumeration.
    p[4]=0;model.update(p,memory.get(),true);
    auto scalePos=centre(C_SCALE);
    auto w=model.wheel(scalePos.first,scalePos.second,-1.);
    CHECK(w.size()==1&&w[0].first==4&&w[0].second==1);apply(w);
    CHECK(model.wheel(-1,-1,-1.).empty());
    apply(click(C_FREE));select(C_FAMILY,4);
    apply(click(C_RESET_NOTE));
    CHECK(p[1]==unsigned(mpk225::ChordFamilies::shape(mpk225::ChordFamily::Sus,0)));
    apply(click(C_RESET_ALL));
    CHECK(p[1]==unsigned(mpk225::ChordFamilies::shape(mpk225::ChordFamily::Major,0)));
    apply(click(C_SMART));const bool oldLight=model.light;CHECK(click(C_LOGO).empty());CHECK(model.light!=oldLight);
    std::puts("PASS: main keyboard navigation, unrelated automation cursor retention, picker wheel, FREE reset and logo theme parity");
    // Exact captured pitches/velocities, stored name, memory revision and
    // command semantics. This uses the same wire objects as the host plugin.
    auto bankMemory=std::make_unique<MusicalMemory>();
    MemoryEdits memoryEdits;
    uint8_t pitches[]={48,55,60,64,67,71},vels[]={81,82,83,84,85,86};
    auto capture=Capture::make(60,0,60,0,0,unsigned(mpk225::ChordType::Major),0,pitches,vels,6);
    CHECK(capture.valid());
    FeedbackFrame frame{};frame.sequence=1;frame.last=frame.trail[0]=capture;frame.status=4097;
    CHECK(model.setFeedback(frame));CHECK(!model.setFeedback(frame));
    FeedbackBank feedbackBank;feedbackBank.publish(frame);FeedbackFrame decoded{};
    CHECK(feedbackBank.read(decoded)&&decoded.valid()&&decoded.last.note(5)==71&&decoded.last.velocity(5)==86);
    model.memoryMeta=memoryEdits.meta();model.update(p,bankMemory.get(),true);
    CHECK(model.view.playing&&model.view.held[0]&&model.view.trailSet[0]&&model.view.selKey==0);
    CHECK(model.controls()[C_KEEP].enabled&&model.controls()[C_STORE].enabled);
    auto sync=[&]{model.memoryMeta=memoryEdits.meta();model.update(p,bankMemory.get(),true);};
    const std::string fiveNoteLimit="ASSIGNMENT REQUIRES AT MOST FIVE NOTES; SAVE TO BANK OR SKETCH";
    // A six-note voicing cannot be a five-note key assignment. Quick KEEP and
    // the LAST PLAYED cell refuse it explicitly: no edit, no audition, no
    // mutation, and a status line that says why and what to do instead.
    model.takeAuditions();model.takeMemoryEdits();
    const auto revisionBefore=memoryEdits.meta().revision;
    auto [pinX,pinY]=centre(C_KEEP);model.mouseDown(pinX,pinY);
    CHECK(model.view.pressed==C_KEEP);CHECK(!bankMemory->pins[60].count);
    CHECK(model.mouseUp(pinX,pinY).empty());
    CHECK(model.view.lastLine==fiveNoteLimit);
    CHECK(model.controls()[C_TRAIL0].enabled&&click(C_TRAIL0).empty());
    CHECK(model.takeAuditions().empty()&&model.takeMemoryEdits().empty());
    CHECK(!bankMemory->pins[60].count&&memoryEdits.meta().revision==revisionBefore);
    sync();CHECK(model.view.lastLine==fiveNoteLimit&&!model.view.anyPinned&&!model.view.canUndo);
    // Normal five-note assignment from a separate valid capture.
    uint8_t pitches5[]={48,55,60,64,67},vels5[]={71,72,73,74,75};
    auto capture5=Capture::make(60,0,60,0,0,unsigned(mpk225::ChordType::Major),0,pitches5,vels5,5);
    CHECK(capture5.valid());
    // Hearing an audition (mode 5) is not a newly performed chord: the refusal stays.
    FeedbackFrame heard=frame;++heard.sequence;
    heard.last=Capture::make(60,0,60,0,0,unsigned(mpk225::ChordType::Major),5,pitches5,vels5,5);
    CHECK(heard.last.mode()==5&&model.setFeedback(heard));sync();
    CHECK(model.view.lastLine==fiveNoteLimit);
    FeedbackFrame frame5=frame;frame5.sequence=heard.sequence+1;frame5.last=frame5.trail[0]=capture5;
    CHECK(model.setFeedback(frame5));sync();
    CHECK(model.view.lastLine.rfind("PLAYED: ",0)==0); // a new played chord replaces the refusal
    model.mouseDown(pinX,pinY);CHECK(model.view.pressed==C_KEEP);
    auto pinEdits=model.mouseUp(pinX,pinY);CHECK(pinEdits.size()==1);
    CHECK(model.takeAuditions().empty());
    auto cmd=model.command(pinEdits[0].first-EditorModel::memEditId,pinEdits[0].second);
    CHECK(memoryEdits.apply(*bankMemory,cmd));CHECK(bankMemory->pins[60].count==5&&bankMemory->pins[60].notes[4]==67);
    CHECK(!memoryEdits.apply(*bankMemory,cmd)); // identical pin resent: refused
    {   // A non-idempotent Store built against the old revision is refused for staleness alone.
        const auto stale=model.command(unsigned(MemAction::Store),0);
        CHECK(stale.revision!=memoryEdits.meta().revision&&stale.capture.count()==5);
        const auto sizeBefore=bankMemory->size;
        CHECK(!memoryEdits.apply(*bankMemory,stale)&&bankMemory->size==sizeBefore);
    }
    sync();CHECK(model.view.canUndo&&model.view.anyPinned);
    // A different chord on an assigned key is not a quick overwrite.
    uint8_t minor5[]={48,55,60,63,67};
    FeedbackFrame conflict=frame5;++conflict.sequence;
    conflict.last=conflict.trail[0]=Capture::make(60,0,60,0,0,unsigned(mpk225::ChordType::Minor),0,minor5,vels5,5);
    CHECK(conflict.last.valid()&&model.setFeedback(conflict));sync();
    const auto revisionAssigned=memoryEdits.meta().revision;
    CHECK(click(C_KEEP).empty()&&model.view.lastLine=="KEY ALREADY ASSIGNED: RIGHT-CLICK TO REPLACE");
    CHECK(bankMemory->pins[60].notes[3]==64&&memoryEdits.meta().revision==revisionAssigned);
    frame5.sequence=conflict.sequence+1;CHECK(model.setFeedback(frame5));sync();
    auto act=[&](int id){auto edits=click(id);CHECK(edits.size()==1);
        auto c=model.command(edits[0].first-EditorModel::memEditId,edits[0].second);CHECK(memoryEdits.apply(*bankMemory,c));sync();};
    act(C_UNDO);CHECK(!bankMemory->pins[60].count&&!model.view.canUndo);
    act(C_KEEP);CHECK(bankMemory->pins[60].count==5&&model.view.canUndo);
    CHECK(click(C_CLEAR_PINS).empty()&&model.view.clearPinsArmed);
    click(C_TILE0+1);CHECK(!model.view.clearPinsArmed);
    CHECK(click(C_CLEAR_PINS).empty());act(C_CLEAR_PINS);CHECK(!model.view.anyPinned);
    CHECK(model.takeAuditions().empty());
    // Restore the exact six-note capture for STORE: SKETCH keeps all six.
    frame.sequence=frame5.sequence+1;CHECK(model.setFeedback(frame));sync();
    act(C_STORE);CHECK(bankMemory->size==1&&bankMemory->sketch[0].count==6&&bankMemory->sketch[0].velocity[5]==86);
    act(C_MEM_UNDO);CHECK(bankMemory->size==0);act(C_MEM_REDO);CHECK(bankMemory->size==1);
    CHECK(model.memoryShortcut(MemAction::Store,true).empty());
    for(auto action:{MemAction::Store,MemAction::UndoSketch,MemAction::RedoSketch,MemAction::UndoSketch}){
        auto e=model.memoryShortcut(action,false);CHECK(e.size()==1);
        CHECK(memoryEdits.apply(*bankMemory,model.command(e[0].first-EditorModel::memEditId,e[0].second)));sync();
    }
    CHECK(bankMemory->size==1);
    // Incoming played chord changes between press and release: cancel, don't
    // pin or store a different chord from the one the user saw on mouse-down.
    auto [storeX,storeY]=centre(C_STORE);model.mouseDown(storeX,storeY);
    ++frame.sequence;CHECK(model.setFeedback(frame));sync();
    CHECK(model.mouseUp(storeX,storeY).empty()&&bankMemory->size==1);
    const auto encoded=encodeMemory(memoryEdits.meta(),*bankMemory);
    auto decodedMemory=std::make_unique<MusicalMemory>();MemoryMeta meta{};
    CHECK(decodeMemory(encoded.data(),encoded.size(),meta,*decodedMemory)&&decodedMemory->size==1);
    CHECK(!decodeMemory(encoded.data(),encoded.size()-1,meta,*decodedMemory));
    MemoryInbox inbox;CHECK(inbox.receive(encoded.data(),encoded.size()));MemoryMeta received{};
    CHECK(inbox.take(*decodedMemory,received)&&received.revision==meta.revision);
    // Name is captured with pinned/sketch chords, never re-derived from a
    // pin that might have changed since the user played it.
    auto named=Capture::make(62,1,62,127,127,0,3,pitches,vels,6,"Saved harmony");
    CHECK(named.valid());auto namedItem=captureItem(named,*bankMemory,false);
    CHECK(std::string(namedItem.name.data())=="Saved harmony");
    MemoryCommand append{memoryEdits.meta().revision,uint64_t(MemAction::Store),0,0,named};
    CHECK(memoryEdits.apply(*bankMemory,append)&&bankMemory->size==2);
    MemoryCommand move{memoryEdits.meta().revision,uint64_t(MemAction::Move),1,0,{}};
    CHECK(memoryEdits.apply(*bankMemory,move)&&std::string(bankMemory->sketch[0].name.data())=="Saved harmony");
    MemoryCommand remove{memoryEdits.meta().revision,uint64_t(MemAction::Remove),0,0,{}};
    CHECK(memoryEdits.apply(*bankMemory,remove)&&bankMemory->size==1);
    memoryEdits.restored();CHECK(!memoryEdits.meta().canUndoSketch()&&!memoryEdits.meta().canRedoSketch());
    std::puts("PASS: feedback capture, native control timing, PIN/undo/confirm, STORE/undo/redo, stale command rejection, move/remove, wire roundtrip and malformed input");

    EditorState project;
    EditorModel presetEditor(&project);
    EditorModel::Values presetValues{};
    presetValues[2]=1;presetValues[3]=8;presetValues[5]=1;presetValues[6]=1;
    presetValues[23]=startIndex(60);presetValues[30]=0;presetValues[34]=16;presetValues[35]=1;
    presetValues[8]=1;presetValues[25]=1;presetValues[26]=2;presetValues[27]=1;presetValues[28]=2;presetValues[29]=1;presetValues[31]=1;presetValues[32]=1;presetValues[33]=1;presetValues[36]=1;
    presetEditor.update(presetValues,bankMemory.get(),true);
    auto invoke=[&](int id){
        const auto area=presetEditor.controls()[id].r;
        return presetEditor.click(area.x+area.w/2,area.y+area.h/2);
    };
    auto applyPresetValues=[&](const EditorModel::Edits& changes){
        for(const auto& [id,value]:changes)presetValues[id]=value;
        presetEditor.update(presetValues,bankMemory.get(),true);
    };
    CHECK(invoke(C_PRESET).empty()&&presetEditor.menu.panel);
    CHECK(presetEditor.selectPopup(PA_NAME).empty());
    for(char ch:std::string("Parity"))presetEditor.popupLetter(ch);
    CHECK(presetEditor.view.presetName=="Parity");
    CHECK(presetEditor.popupKey(PK_ENTER).empty()&&presetEditor.menu.listing);
    CHECK(presetEditor.selectPopup(1).empty()&&presetEditor.menu.panel);
    CHECK(project.userPresets.size()==1&&!presetTextHasKey(project.userPresets[0].text));
    CHECK(presetEditor.selectPopup(PA_COPY_TEXT).empty()&&presetEditor.menu.listing);
    CHECK(presetEditor.selectPopup(0).empty());
    const auto shared=presetEditor.takeCopy();
    CHECK(!shared.empty()&&presetTextHasKey(shared));
    // The fallback is shared across editor instances but not project state.
    CHECK(localEditorClipboard().paste().empty());
    localEditorClipboard().copy(shared);
    presetEditor.reportPlatformNotice("COPIED WITHIN LEIA ONLY");
    CHECK(presetEditor.view.lastLine=="COPIED WITHIN LEIA ONLY");
    EditorState otherProject;
    EditorModel other(&otherProject);
    other.update(presetValues,memory.get(),true);
    other.importPreset(localEditorClipboard().paste());
    CHECK(otherProject.userPresets.size()==1&&otherProject.userPresets[0].text==shared);
    CHECK(project.userPresets.size()==1);
    presetEditor.importPreset(localEditorClipboard().paste());
    CHECK(project.userPresets.size()==2&&project.userPresets[1].name=="Parity (2)");
    localEditorClipboard().clear();
    CHECK(localEditorClipboard().paste().empty());
    std::puts("PASS: process-local preset clipboard fallback, cross-editor import and explicit notice");
    const auto& allPresets=presetEditor.menu.menu.order;
    const auto preset=std::find_if(allPresets.begin(),allPresets.end(),[](const PresetRef& ref){return ref.builtin;});
    CHECK(preset!=allPresets.end());
    const auto presetName=kBuiltinPresets[preset->index].name;
    applyPresetValues(presetEditor.selectPopup(int(preset-allPresets.begin())));
    CHECK(project.presetName==presetName&&presetEditor.view.presetName.empty()&&presetEditor.takePresetApply()&&presetValues[3]==8);
    CHECK(presetEditor.view.undoLoad);
    CHECK(presetValues[8]==1&&presetValues[25]==1&&presetValues[26]==2&&presetValues[27]==1&&presetValues[28]==2&&presetValues[29]==1&&presetValues[30]==0&&presetValues[31]==1&&presetValues[32]==1&&presetValues[33]==1&&presetValues[36]==1);
    applyPresetValues(presetEditor.selectPopup(PA_UNDO_LOAD));
    CHECK(project.presetName=="Parity"&&presetEditor.view.presetName=="Parity"&&presetEditor.takePresetApply()&&!presetEditor.view.undoLoad);
    presetEditor.dismiss();
    invoke(C_MENU);
    CHECK(presetEditor.selectPopup(MC_HELP).empty()&&presetEditor.menu.help);
    CHECK(presetEditor.menu.helpSections==pluginHelp);
    std::puts("PASS: shared preset panel, keyless save, clipboard text, duplicate import, built-in load and undo, host help");
    presetEditor.dismiss();
    CHECK(project.controlColours&&presetEditor.view.controlColours);
    invoke(C_MENU);
    CHECK(presetEditor.selectPopup(MC_CONTROL_COLOURS).empty()&&!project.controlColours&&!presetEditor.view.controlColours);
    presetEditor.dismiss();
    const auto mono=presetEditor.render();
    for(auto px:mono.px)CHECK(px<16);
    invoke(C_MENU);
    CHECK(presetEditor.selectPopup(MC_CONTROL_COLOURS).empty()&&project.controlColours&&presetEditor.view.controlColours);
    presetEditor.dismiss();
    const auto coloured=presetEditor.render();
    CHECK(std::any_of(coloured.px.begin(),coloured.px.end(),[](uint8_t px){return px>=16;}));
    std::puts("PASS: VST3 colour menu toggles the same shared renderer and preserves monochrome path");

    // Render using production plugin model, both themes; palette bounds.
    if(argc>1)std::filesystem::create_directories(argv[1]);
    for(bool light:{false,true}){
        model.light=light;model.update(p,memory.get(),true);
        for(unsigned mode:{1u,2u,3u}){
            p[0]=0;p[2]=mode==1;p[22]=mode==3;model.update(p,memory.get(),true);
            const auto c=model.render();
            CHECK(c.w==zoomW(0)&&c.h==zoomH(0));
            for(auto pixel:c.px)CHECK(pixel<kPaletteCount);
            if(argc>1){
                const auto path=(std::filesystem::path(argv[1])/("leia-vst3-"+std::to_string(mode)+(light?"-light.png":"-dark.png"))).string();
                CHECK(writeFile(path,encodePng(c,palette(light),kPaletteCount)));
            }
        }
    }
    std::puts("PASS: native-layout editor model, real hit testing, popup scroll and selection, all musical parameter edits, both palettes, six rendered views");
}
