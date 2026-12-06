#pragma once
#include "EditorModel.h"
#include "SequencePanel.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/cclipboard.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cfileselector.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/cvstguitimer.h"
#include "vstgui/lib/events.h"
#include <limits>
#include <cstring>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "vstgui/lib/platform/win32/win32factory.h"
#include "NativeIndexedBitmap.h"
#elif defined(__linux__)
#include "EditorClipboard.h"
#include "LinuxClipboard.h"
#include "vstgui/lib/platform/iplatformbitmap.h"
#include "vstgui/lib/platform/linux/linuxfactory.h"
#include "vstgui/lib/platform/platform_x11.h"
#include "public.sdk/source/vst/vstgui_linux_runloop_support.h"
#include <unistd.h>
#endif

namespace leia::plugin {
class PixelView final:public VSTGUI::CView {
public:
    PixelView(const VSTGUI::CRect& size,Steinberg::Vst::EditController& c,
              const MusicalMemory& memory,const unsigned& revision,EditorState& preferences,int zoom,
              const FeedbackBank& feedback,const OutputClient& output,const MemoryMeta& meta,SequenceEditorClient& sequenceClient,std::function<void()> request,
              std::function<void(const MemoryCommand&)> edit,std::function<bool(const AuditionCommand&)> audition,
              std::function<void(const EditorModel::Edits&)> preset,std::function<void(int)> resize,std::function<void(bool)> detach)
        :CView(size),controller_(c),memory_(memory),revision_(revision),preferences_(preferences),
         feedback_(feedback),output_(output),meta_(meta),request_(std::move(request)),edit_(std::move(edit)),
         audition_(std::move(audition)),preset_(std::move(preset)),resize_(std::move(resize)),model_(&preferences),
         sequenceClient_(sequenceClient),sequencePanel_(sequenceClient,meta,audition_,std::move(detach)){
        setWantsFocus(true);
        model_.zoom=zoom;
        refresh(true);
        scrollTimer_=VSTGUI::owned(new VSTGUI::CVSTGUITimer([this](VSTGUI::CVSTGUITimer* timer){
            if(!model_.paging()){timer->stop();return;}
            const auto metrics=useMetrics();
            model_.repeatScroll();redraw_=true;invalid();
            if(timer->getFireTime()!=chordsgui::kScrollRepeatMs)timer->setFireTime(chordsgui::kScrollRepeatMs);
        },chordsgui::kScrollFirstDelayMs,false));
    }
    ~PixelView()noexcept override{if(scrollTimer_)scrollTimer_->stop();}
    void resize(const VSTGUI::CRect& size,int zoom){
        if(model_.zoom!=zoom){
            cancelGestures();
            model_.zoom=zoom;
        }
        setViewSize(size);
        setMouseableArea(size);
        refresh(true);
    }
    void refresh(bool force=false){
        EditorModel::Values values{};
        for(unsigned i=0;i<values.size();++i)
            values[i]=static_cast<unsigned>(std::lround(std::clamp(controller_.getParamNormalized(i),0.,1.)*EditorModel::maximum(i)));
        FeedbackFrame f{};const bool liveChanged=feedback_.read(f)&&model_.setFeedback(f);
        const bool outputChanged=model_.setOutput(output_.snapshot(outputNowMs()));
        const bool sequenceChanged=seenSequence_!=sequenceClient_.update;
        seenSequence_=sequenceClient_.update;
        const bool changed=force||seen_!=revision_||values!=model_.values||liveChanged||outputChanged||model_.light!=preferences_.light||sequenceChanged;
        if(!changed)return;
        seen_=revision_;
        const auto metrics=useMetrics();
        model_.light=preferences_.light;
        model_.memoryMeta=meta_;
        model_.update(values,&memory_,true);
        redraw_=true;invalid();
    }
    void tick(){
        if(model_.holdToken&&++holdTicks_>=10){
            holdTicks_=0;
            model_.renewHold();
            dispatchPending();
        }
        const auto before=revision_;request_();
        if(sequencePanel_.active()||!sequenceClient_.revision||before!=revision_){if(sequenceClient_.poll)sequenceClient_.poll();}
        if(++sequenceHoldTicks_>=10){sequenceHoldTicks_=0;sequencePanel_.renew();}
        refresh();
    }
    seq::Page sequencePage()const{return sequencePanel_.state.page;}
    void setSequenceNavigation(std::function<bool(seq::Page)> f){sequenceNavigation_=std::move(f);}
    using ExternalDrop=std::function<bool(const seq::Chord&,uint64_t,int,int,bool)>;
    void setExternalDrop(ExternalDrop f){externalDrop_=std::move(f);}
    bool receiveExternalDrop(const seq::Chord& chord,uint64_t revision,int px,int py,bool replace){
        const auto metrics=useMetrics();sequenceClient_.take();
        const bool changed=sequencePanel_.externalDrop(chord,revision,canvasCoordinate(px),canvasCoordinate(py),replace);
        redraw_=true;invalid();return changed;
    }
    void setSequencePage(seq::Page page,bool detached=false){
        sequencePanel_.cancel();sequencePanel_.state.page=page;sequencePanel_.state.detached=detached;redraw_=true;invalid();
        if(page!=seq::Page::Main&&sequenceClient_.poll)sequenceClient_.poll();
    }
    void cancelGestures(){
        const auto metrics=useMetrics();
        scrollTimer_->stop();
        model_.cancel();sequencePanel_.cancel();
        applyEdits({});
    }
    void draw(VSTGUI::CDrawContext* ctx)override{
        using namespace VSTGUI;
        // Cairo's pinned VSTGUI backend ignores the interpolation-quality
        // argument, so scaling a small bitmap blurs pixels and even its
        // outer alpha. Cache an integer-expanded bitmap on Linux instead.
        const int k=chordsgui::kZoomMult[model_.zoom];
#if defined(__linux__)
        const int bitmapScale=k;
#else
        const int bitmapScale=1;
#endif
        if(redraw_){
            const auto metrics=useMetrics();
            if(sequencePanel_.active())sequencePanel_.render(canvas_);
            else {model_.renderInto(canvas_);if(model_.picker<0)sequencePanel_.drawMain(canvas_,model_.view);}
            bitmap_=nullptr;
            bool available=true;
#if defined(_WIN32)
            // VSTGUI initializes its WIC factory on the host's module-loading
            // thread. Some hosts load without COM initialized. Do not call
            // the SDK's bitmap constructor when that factory is null.
            auto* factory=getPlatformFactory().asWin32Factory();
            available=factory&&factory->getWICImagingFactory()!=nullptr;
#endif
            if(available){
                auto image=owned(new CBitmap(CPoint(canvas_.w*bitmapScale,canvas_.h*bitmapScale)));
                if(auto* pixels=CBitmapPixelAccess::create(image.get())){
                    auto pal=chordsgui::palette(model_.view.light);
#if defined(__linux__)
                    if(bitmapScale>1){
                        // Obtain the native pixel layout via VSTGUI rather
                        // than assuming BGRA or host endianness.
                        std::array<uint32_t,chordsgui::kPaletteCount> nativeColours{};
                        for(unsigned i=0;i<nativeColours.size();++i){
                            const auto rgb=pal[i];
                            pixels->setColor(CColor(uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),255));
                            pixels->getValue(nativeColours[i]);
                        }
                        auto* access=pixels->getPlatformBitmapPixelAccess();
                        const size_t width=size_t(canvas_.w)*bitmapScale;
                        const size_t bytes=width*sizeof(uint32_t);
                        if(access&&access->getAddress()&&access->getBytesPerRow()>=bytes){
                            expandedRow_.resize(width);
                            auto& row=expandedRow_;
                            for(int y=0;y<canvas_.h;++y){
                                for(int x=0;x<canvas_.w;++x)
                                    std::fill_n(row.data()+size_t(x)*bitmapScale,bitmapScale,
                                        nativeColours[canvas_.px[size_t(y)*canvas_.w+x]]);
                                auto* dest=access->getAddress()+size_t(y)*bitmapScale*access->getBytesPerRow();
                                for(int repeat=0;repeat<bitmapScale;++repeat)
                                    std::memcpy(dest+size_t(repeat)*access->getBytesPerRow(),row.data(),bytes);
                            }
                            bitmap_=image;
                        }
                    }else
#endif
                    {
#if defined(_WIN32)
                        if(!fillNativeIndexed<chordsgui::kPaletteCount>(*pixels,canvas_.px.data(),
                            canvas_.w,canvas_.h,pal))
#endif
                        for(size_t i=0;i<canvas_.px.size();++i){
                            uint32_t rgb=pal[canvas_.px[i]];
                            pixels->setColor(CColor(uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),255));
                            if(i+1<canvas_.px.size())++(*pixels);
                        }
                        bitmap_=image;
                    }
                    pixels->forget();
                }
            }
            redraw_=false;
        }
        if(bitmap_&&bitmapScale>1){
            bitmap_->draw(ctx,CRect(0,0,canvas_.w*bitmapScale,canvas_.h*bitmapScale));
            setDirty(false);
            return;
        }
        CGraphicsTransform transform;
        transform.scale(k,k);
        const CDrawContext::Transform scale(*ctx,transform);
        if(bitmap_)bitmap_->draw(ctx,CRect(0,0,canvas_.w,canvas_.h));
        else {
            // Pixel-exact fallback using horizontal runs; no platform bitmap
            // or external resources. This path is UI-thread only.
            const auto pal=chordsgui::palette(model_.view.light);
            for(int y=0;y<canvas_.h;++y){
                for(int x=0;x<canvas_.w;){
                    int end=x+1;auto role=canvas_.px[size_t(y)*canvas_.w+x];
                    while(end<canvas_.w&&canvas_.px[size_t(y)*canvas_.w+end]==role)++end;
                    uint32_t rgb=pal[role];
                    ctx->setFillColor(CColor(uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),255));
                    ctx->drawRect(CRect(x,y,end,y+1),kDrawFilled);
                    x=end;
                }
            }
        }
        setDirty(false);
    }
    void applyEdits(const EditorModel::Edits& edits){
        const bool pending=dispatchPending();
        const bool preset=model_.takePresetApply();
        if(preset)preset_(edits);
        for(auto [id,value]:edits){
            if(id==EditorModel::memEditId){controller_.sendMessageID(panicMessage);continue;}
            if(id>EditorModel::memEditId){edit_(model_.command(id-EditorModel::memEditId,value));continue;}
            editParameter(id,value);
        }
        if(preferences_.light!=model_.light){
            preferences_.light=model_.light;
            controller_.setDirty(true);
        }
        if(model_.requestedZoom>=0)resize_(std::exchange(model_.requestedZoom,-1));
        if(const auto text=model_.takeCopy();!text.empty())copyText(text);
        if(model_.takePaste())pastePreset();
        const auto file=model_.takeFileAction();
        if(file!=EditorModel::FileAction::None)chooseFile(file);
        const bool projectEdit=model_.takeProjectEdit();
        if(projectEdit)controller_.setDirty(true);
        if(pending||preset||projectEdit||!edits.empty())refresh(true);
        redraw_=true;invalid();
    }
    void onMouseDownEvent(VSTGUI::MouseDownEvent& e)override{
        const bool left=e.buttonState.isLeft();
        if(!left&&!e.buttonState.isRight())return;
        const auto metrics=useMetrics();
        if(getFrame())getFrame()->setFocusView(this);
        scrollTimer_->stop();
        const auto x=canvasCoordinate(e.mousePosition.x),y=canvasCoordinate(e.mousePosition.y);
        if(sequencePanel_.active()){if(left)sequencePanel_.press(x,y);redraw_=true;invalid();e.consumed=true;return;}
        if(left&&model_.picker<0&&sequencePanel_.mainPress(x,y)){model_.cancel();applyEdits({});e.consumed=true;return;}
        model_.mouseDown(canvasCoordinate(e.mousePosition.x),canvasCoordinate(e.mousePosition.y),left,
                         e.modifiers.has(VSTGUI::ModifierKey::Shift),int(e.clickCount));
        if(model_.dragging()){
            dragSequenceRevision_=sequenceClient_.revision;auto item=model_.drag.item;
            const int source=model_.drag.source;
            if(source>=chordsgui::C_TRAIL0&&source<chordsgui::C_TRAIL0+chordsgui::kTrailCells){
                auto exact=EditorModel::fromCapture(model_.feedback.trail[source-chordsgui::C_TRAIL0]);if(exact.valid())item=exact;
            }
            dragChord_=seq::Chord::fromMemory(item);
        }else {dragChord_={};dragSequenceRevision_=0;}
        if(model_.paging()){
            scrollTimer_->setFireTime(chordsgui::kScrollFirstDelayMs);scrollTimer_->start();
        }
        applyEdits({});e.consumed=true;
    }
    void onMouseUpEvent(VSTGUI::MouseUpEvent& e)override{
        const auto metrics=useMetrics();
        scrollTimer_->stop();
        const auto x=canvasCoordinate(e.mousePosition.x),y=canvasCoordinate(e.mousePosition.y);
        if(sequencePanel_.active()){sequencePanel_.release(x,y);redraw_=true;invalid();e.consumed=true;return;}
        if(sequencePanel_.mainRelease(x,y)){if(sequencePanel_.active()&&sequenceNavigation_&&sequenceNavigation_(sequencePanel_.state.page))sequencePanel_.state.page=seq::Page::Main;redraw_=true;invalid();e.consumed=true;return;}
        if(model_.drag.active&&externalDrop_&&externalDrop_(dragChord_,dragSequenceRevision_,int(e.mousePosition.x),int(e.mousePosition.y),e.modifiers.has(VSTGUI::ModifierKey::Shift))){
            model_.cancel();applyEdits({});e.consumed=true;return;
        }
        applyEdits(model_.mouseUp(x,y));
        e.consumed=true;
    }
    void onMouseCancelEvent(VSTGUI::MouseCancelEvent& e)override{
        cancelGestures();e.consumed=true;
    }
    void looseFocus()override{
        cancelGestures();CView::looseFocus();
    }
    void onMouseExitEvent(VSTGUI::MouseExitEvent&)override{
        if(model_.listBar.held()||model_.menu.bar.held()||model_.dragging())return;
        const auto metrics=useMetrics();
        if(sequencePanel_.active()||sequencePanel_.mainOverlay())sequencePanel_.move(-1,-1);else model_.mouseMove(-1,-1);redraw_=true;invalid();
    }
    void onMouseWheelEvent(VSTGUI::MouseWheelEvent& e)override{
        if(e.deltaY==0)return;
        const auto metrics=useMetrics();
        if(sequencePanel_.active()||sequencePanel_.mainOverlay()){sequencePanel_.wheel(e.deltaY>0?1:-1);redraw_=true;invalid();e.consumed=true;return;}
        applyEdits(model_.wheel(canvasCoordinate(e.mousePosition.x),canvasCoordinate(e.mousePosition.y),e.deltaY));
        e.consumed=true;
    }
    void onMouseMoveEvent(VSTGUI::MouseMoveEvent& e)override{
        const auto metrics=useMetrics();
        if(sequencePanel_.active()||sequencePanel_.mainOverlay()){sequencePanel_.move(canvasCoordinate(e.mousePosition.x),canvasCoordinate(e.mousePosition.y));redraw_=true;invalid();return;}
        model_.mouseMove(canvasCoordinate(e.mousePosition.x),canvasCoordinate(e.mousePosition.y));
        applyEdits({});
    }
    void onKeyboardEvent(VSTGUI::KeyboardEvent& e)override{
        using namespace VSTGUI;
        using namespace chordsgui;
        const auto metrics=useMetrics();
        const bool ctrl=e.modifiers.has(ModifierKey::Control),alt=e.modifiers.has(ModifierKey::Alt);
        const bool shift=e.modifiers.has(ModifierKey::Shift);
        const unsigned key=e.virt==VirtualKey::None?unsigned(e.character):256+unsigned(e.virt);
        if(e.type==EventType::KeyUp){
            if(model_.keyRelease(key)){applyEdits({});e.consumed=true;}
            return;
        }
        if(e.type!=EventType::KeyDown)return;
        if(sequencePanel_.active()||sequencePanel_.mainOverlay()){
            PopKey k=PK_ESC;bool mapped=true;int character=int(e.character);
            switch(e.virt){
                case VirtualKey::Up:k=PK_UP;break;case VirtualKey::Down:k=PK_DOWN;break;case VirtualKey::Left:k=PK_LEFT;break;case VirtualKey::Right:k=PK_RIGHT;break;
                case VirtualKey::Home:k=PK_HOME;break;case VirtualKey::End:k=PK_END;break;case VirtualKey::PageUp:k=PK_PGUP;break;case VirtualKey::PageDown:k=PK_PGDN;break;
                case VirtualKey::Return:case VirtualKey::Enter:k=PK_ENTER;break;case VirtualKey::Escape:k=PK_ESC;break;
                case VirtualKey::Tab:character=9;mapped=false;break;case VirtualKey::Back:character=8;mapped=false;break;default:mapped=false;break;
            }
            if(sequencePanel_.key(mapped?k:static_cast<PopKey>(-1),character,ctrl,e.isRepeat)){redraw_=true;invalid();e.consumed=true;}return;
        }
        if(model_.picker<0){
            const auto ch=e.character;
            if(!ctrl&&!alt&&!shift&&e.virt==VirtualKey::F10){
                if(!e.isRepeat)editParameter(0,controller_.getParamNormalized(0)<.5?1u:0u);
                applyEdits({});e.consumed=true;return;
            }
            if(!alt&&(e.virt==VirtualKey::Insert||(ctrl&&(e.virt==VirtualKey::Return||e.virt==VirtualKey::Enter)))){
                applyEdits(model_.memoryShortcut(MemAction::Store,e.isRepeat));e.consumed=true;return;
            }
            if(ctrl&&!alt&&(ch=='z'||ch=='Z'||ch=='y'||ch=='Y')){
                applyEdits(model_.memoryShortcut(ch=='z'||ch=='Z'?MemAction::UndoSketch:MemAction::RedoSketch,e.isRepeat));
                e.consumed=true;return;
            }
            if(!ctrl&&!alt){
                int cell=-1;
                if(e.virt>=VirtualKey::NumPad1&&e.virt<=VirtualKey::NumPad8)cell=int(e.virt)-int(VirtualKey::NumPad1);
                else if(ch>='1'&&ch<='8')cell=int(ch-'1');
                if(cell>=0&&model_.keyHold(C_MEM0+cell,key,e.isRepeat)){applyEdits({});e.consumed=true;return;}
                if((e.virt==VirtualKey::Return||e.virt==VirtualKey::Enter||e.virt==VirtualKey::Space)&&
                   model_.keyHold(model_.view.focus,key,e.isRepeat)){applyEdits({});e.consumed=true;return;}
                if(!e.isRepeat&&model_.cellIndex(model_.view.focus)>=0){
                    if(e.virt==VirtualKey::Delete){applyEdits(model_.editFocused(true));e.consumed=true;return;}
                    if(shift&&(e.virt==VirtualKey::Left||e.virt==VirtualKey::Right)){
                        applyEdits(model_.editFocused(false,e.virt==VirtualKey::Left?-1:1));e.consumed=true;return;
                    }
                    if(shift&&e.virt==VirtualKey::F10){
                        const auto r=model_.controls()[model_.view.focus].r;
                        model_.openContext(model_.view.focus,r.x,r.y+r.h,true);
                        applyEdits({});e.consumed=true;return;
                    }
                }
            }
            using K=EditorModel::FocusKey;
            K k=K::Escape;
            switch(e.virt){
                case VirtualKey::Tab:k=e.modifiers.has(ModifierKey::Shift)?K::BackTab:K::Tab;break;
                case VirtualKey::Up:k=K::Up;break;case VirtualKey::Down:k=K::Down;break;
                case VirtualKey::Left:k=K::Left;break;case VirtualKey::Right:k=K::Right;break;
                case VirtualKey::Home:k=K::Home;break;case VirtualKey::End:k=K::End;break;
                case VirtualKey::PageUp:k=K::PageUp;break;case VirtualKey::PageDown:k=K::PageDown;break;
                case VirtualKey::Return:case VirtualKey::Enter:case VirtualKey::Space:k=K::Enter;break;
                case VirtualKey::Escape:k=K::Escape;break;default:return;
            }
            if(e.modifiers.has(ModifierKey::Control)||e.modifiers.has(ModifierKey::Alt))return;
            if(k==K::Escape)scrollTimer_->stop();
            applyEdits(model_.key(k,e.isRepeat));e.consumed=true;return;
        }
        if(e.modifiers.has(ModifierKey::Alt)){
            cancelGestures();e.consumed=true;return;
        }
        const bool helpSelect=ctrl&&(e.character=='a'||e.character=='A');
        const bool helpCopy=ctrl&&(e.character=='c'||e.character=='C');
        if(model_.menu.help&&(e.virt==VirtualKey::Tab||helpSelect||helpCopy)){
            if(e.virt==VirtualKey::Tab)model_.menu.helpTab(shift);
            else if(helpSelect)model_.menu.helpSelectAll();
            else {
                const auto text=model_.menu.helpCopyText();
                if(!text.empty())copyText(text);
            }
            model_.syncPopup();
            redraw_=true;invalid();e.consumed=true;return;
        }
        if(model_.menu.panel&&model_.menu.pv.editing&&e.virt==VirtualKey::Back){
            model_.popupLetter(8);
            applyEdits({});e.consumed=true;return;
        }
        PopKey k=PK_ESC;
        switch(e.virt){
            case VirtualKey::Up:k=PK_UP;break;case VirtualKey::Down:k=PK_DOWN;break;
            case VirtualKey::Left:k=PK_LEFT;break;case VirtualKey::Right:k=PK_RIGHT;break;
            case VirtualKey::Home:k=PK_HOME;break;case VirtualKey::End:k=PK_END;break;
            case VirtualKey::PageUp:k=PK_PGUP;break;case VirtualKey::PageDown:k=PK_PGDN;break;
            case VirtualKey::Return:case VirtualKey::Enter:case VirtualKey::Space:k=PK_ENTER;break;
            case VirtualKey::Escape:k=PK_ESC;break;
            default:
                if(e.character>=32&&e.character<127){model_.popupLetter(int(e.character));redraw_=true;invalid();e.consumed=true;}
                return;
        }
        scrollTimer_->stop();applyEdits(model_.popupKey(k));e.consumed=true;
    }
private:
    void copyText(const std::string& text){
#if defined(__linux__)
        const bool copied=linuxSystemClipboard().copy(text)||VSTGUI::CClipboard::setString(text.c_str());
        if(copied)localEditorClipboard().clear();
        else {
            localEditorClipboard().copy(text);
            model_.reportPlatformNotice("COPIED WITHIN LEIA ONLY");
        }
#else
        const bool copied=VSTGUI::CClipboard::setString(text.c_str());
        if(!copied)model_.reportPlatformNotice("SYSTEM CLIPBOARD UNAVAILABLE");
#endif
    }
    void pastePreset(){
#if defined(__linux__)
        if(const auto text=linuxSystemClipboard().paste();text){model_.importPreset(*text);return;}
#endif
        const auto text=VSTGUI::CClipboard::getString();
        if(text){model_.importPreset((*text).getString());return;}
#if defined(__linux__)
        const auto local=localEditorClipboard().paste();
        if(!local.empty()){model_.importPreset(local);return;}
        model_.reportPlatformNotice("SYSTEM CLIPBOARD UNAVAILABLE");
#else
        model_.importPreset({});
#endif
    }
    void chooseFile(EditorModel::FileAction action){
#if defined(__linux__)
        // The pinned Linux VSTGUI file selector requires one of these
        // executable helpers. Distinguish missing backend from user cancel.
        if(access("/usr/bin/zenity",X_OK)!=0&&access("/usr/bin/kdialog",X_OK)!=0){
            model_.reportPlatformNotice("FILE DIALOG NEEDS ZENITY OR KDIALOG");
            return;
        }
#endif
        using namespace VSTGUI;
        using Action=EditorModel::FileAction;
        const bool tuning=action==Action::LoadTuning||action==Action::SaveTuning;
        const bool load=action==Action::LoadTuning;
        const bool midi=action==Action::ExportMidi;
        auto chooser=owned(CNewFileSelector::create(getFrame(),load?CNewFileSelector::kSelectFile:CNewFileSelector::kSelectSaveFile));
        if(!chooser)return;
        const CFileExtension extension(tuning?"Scala scale":midi?"MIDI file":"Chord sheet",tuning?"scl":midi?"mid":"txt");
        chooser->setTitle(load?"Load Scala scale":tuning?"Save Scala scale":"Export Leia sketch");
        chooser->addFileExtension(extension);
        chooser->setDefaultExtension(extension);
        if(!load)chooser->setDefaultSaveName(tuning?"Leia scale":midi?"Leia sketch.mid":"Leia sketch.txt");
        if(chooser->runModal()&&chooser->getNumSelectedFiles()){
            const char* path=chooser->getSelectedFile(0);
            if(path)model_.fileAction(action,path);
        }
    }
    bool dispatchPending(){
        auto auditions=model_.takeAuditions();
        auto edits=model_.takeMemoryEdits();
        const int page=model_.takePage();
        for(const auto& cmd:auditions){
            if(cmd.action==1)holdTicks_=0;
            if(!audition_(cmd)&&cmd.action==1)model_.stopHold();
        }
        for(const auto& cmd:edits)edit_(cmd);
        if(page>=0)editParameter(24,unsigned(page));
        return !auditions.empty()||!edits.empty()||page>=0;
    }
    void editParameter(unsigned id,unsigned value){
        const double normalized=id>=1000?double(value):double(value)/EditorModel::maximum(id);
        if(controller_.beginEdit(id)!=Steinberg::kResultOk)return;
        controller_.setParamNormalized(id,normalized);
        controller_.performEdit(id,normalized);
        controller_.endEdit(id);
    }
    chordsgui::UseSize useMetrics()const{return chordsgui::UseSize(chordsgui::kZoomMetrics[model_.zoom]);}
    int canvasCoordinate(double coordinate)const{
        return int(std::floor(coordinate/chordsgui::kZoomMult[model_.zoom]));
    }
    Steinberg::Vst::EditController& controller_;
    const MusicalMemory& memory_;
    const unsigned& revision_;
    EditorState& preferences_;
    const FeedbackBank& feedback_;
    const OutputClient& output_;
    const MemoryMeta& meta_;
    std::function<void()> request_;
    std::function<void(const MemoryCommand&)> edit_;
    std::function<bool(const AuditionCommand&)> audition_;
    std::function<void(const EditorModel::Edits&)> preset_;
    std::function<void(int)> resize_;
    unsigned seen_=0;
    unsigned holdTicks_=0;
    VSTGUI::SharedPointer<VSTGUI::CVSTGUITimer> scrollTimer_;
    EditorModel model_;
    SequenceEditorClient& sequenceClient_;
    SequencePanel sequencePanel_;
    std::function<bool(seq::Page)> sequenceNavigation_;
    ExternalDrop externalDrop_;
    seq::Chord dragChord_{};
    uint64_t dragSequenceRevision_=0;
    uint64_t seenSequence_=0;unsigned sequenceHoldTicks_=0;
    bool redraw_=true;
    VSTGUI::SharedPointer<VSTGUI::CBitmap> bitmap_;
    chordsgui::Canvas canvas_{1,1};
    std::vector<uint32_t> expandedRow_;
};
class PixelEditor final:public Steinberg::Vst::VSTGUIEditor,public Steinberg::IPlugViewContentScaleSupport {
public:
    PixelEditor(Steinberg::Vst::EditController* c,const MusicalMemory& memory,
                const unsigned& revision,EditorState& preferences,const FeedbackBank& feedback,const OutputClient& output,const MemoryMeta& meta,SequenceEditorClient& sequenceClient,
                std::function<void()> request,std::function<void(const MemoryCommand&)> edit,
                std::function<bool(const AuditionCommand&)> audition,std::function<void(const EditorModel::Edits&)> preset)
        :VSTGUIEditor(c),controller_(c),memory_(memory),revision_(revision),preferences_(preferences),
         feedback_(feedback),output_(output),meta_(meta),request_(std::move(request)),edit_(std::move(edit)),
         audition_(std::move(audition)),preset_(std::move(preset)),zoom_(preferences.zoom),sequenceClient_(sequenceClient){
        setRect(rectFor(zoom_));
    }
#if defined(__linux__)
    Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString type)override{
        if(!type)return Steinberg::kInvalidArgument;
#if !defined(LEIA_WAYLAND_EDITOR)
        // The SDK advertises Wayland even if VSTGUI was built without it.
        if(std::strcmp(type,Steinberg::kPlatformTypeWaylandSurfaceID)==0)
            return Steinberg::kResultFalse;
#endif
        return VSTGUIEditor::isPlatformTypeSupported(type);
    }
    Steinberg::tresult PLUGIN_API attached(void* parent,Steinberg::FIDString type)override{
        if(!parent||view_||isPlatformTypeSupported(type)!=Steinberg::kResultTrue)
            return Steinberg::kResultFalse;
        const auto result=VSTGUIEditor::attached(parent,type);
        // SDK base attached() can report success even if open() failed.
        if(result==Steinberg::kResultOk&&!view_){
            VSTGUIEditor::removed();
            return Steinberg::kResultFalse;
        }
        return result;
    }
#endif
    bool PLUGIN_API open(void* parent,const VSTGUI::PlatformType& type)override{
        using namespace VSTGUI;
#if defined(__linux__)
        // VSTGUI 4.15's X11 Frame only initializes its XCB connection when
        // given a non-null run-loop configuration. Also seed the factory
        // before Frame construction: RunLoop::init reads it immediately.
        if(type!=PlatformType::kDefaultNative&&type!=PlatformType::kX11EmbedWindowID)return false;
        const auto* factory=getPlatformFactory().asLinuxFactory();
        if(!factory)return false;
        if(!factory->getRunLoop()){
            auto* context=controller_->getHostContext();
            if(!(context&&Steinberg::Linux::setupVSTGUIRunloop(context))&&
               !(plugFrame&&Steinberg::Linux::setupVSTGUIRunloop(plugFrame)))return false;
        }
        X11::FrameConfig config;
        config.runLoop=factory->getRunLoop();
        if(!config.runLoop)return false;
#endif
        const CRect size(0,0,chordsgui::zoomW(zoom_),chordsgui::zoomH(zoom_));
        frame=new CFrame(size,this);
        frame->setBitmapInterpolationQuality(BitmapInterpolationQuality::kLow);
        auto* view=new PixelView(size,*controller_,memory_,revision_,preferences_,zoom_,feedback_,output_,meta_,sequenceClient_,request_,edit_,audition_,preset_,
            [this](int zoom){requestSize(zoom,true);},[this](bool detach){setDetached(detach);});
        if(!frame->addView(view)){view->forget();frame->forget();frame=nullptr;return false;}
#if defined(__linux__)
        if(!frame->open(parent,type,&config)){frame->forget();frame=nullptr;return false;}
#else
        if(!frame->open(parent,type)){frame->forget();frame=nullptr;return false;}
#endif
        view_=view;
#if defined(_WIN32)
        view_->setExternalDrop([this,parent](const seq::Chord& chord,uint64_t revision,int x,int y,bool replace){
            if(!detachedView_||!detachedWindow_||!IsWindowVisible(detachedWindow_)||IsIconic(detachedWindow_))return false;
            POINT p{x,y};ClientToScreen(static_cast<HWND>(parent),&p);
            auto hit=WindowFromPoint(p);if(hit!=detachedWindow_&&!IsChild(detachedWindow_,hit))return false;
            ScreenToClient(detachedWindow_,&p);RECT r{};GetClientRect(detachedWindow_,&r);if(!PtInRect(&r,p))return false;
            detachedView_->receiveExternalDrop(chord,revision,p.x,p.y,replace);return true; // even rejected drops never delete MAIN source
        });
        view_->setSequenceNavigation([this](seq::Page p){if(!detachedView_||!detachedWindow_)return false;detachedView_->setSequencePage(p,true);ShowWindow(detachedWindow_,SW_RESTORE);SetForegroundWindow(detachedWindow_);return true;});
#endif
        timer_=owned(new CVSTGUITimer([view](CVSTGUITimer*){view->tick();},50,true));
        return true;
    }
    void PLUGIN_API close()override{
        closeDetached(false);
        if(timer_){timer_->stop();timer_=nullptr;}
        if(view_)view_->cancelGestures();
        view_=nullptr;
        if(frame){frame->close();frame=nullptr;}
    }
    Steinberg::tresult PLUGIN_API onFocus(Steinberg::TBool state)override{
        if(view_&&!state)view_->cancelGestures();
        return Steinberg::kResultOk;
    }
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* r)override{
        if(!r)return Steinberg::kInvalidArgument;
        const int z=closestZoom(r->getWidth(),r->getHeight());
        if(r->getWidth()!=chordsgui::zoomW(z)||r->getHeight()!=chordsgui::zoomH(z))return Steinberg::kResultFalse;
        if(frame&&!frame->setSize(r->getWidth(),r->getHeight()))return Steinberg::kResultFalse;
        const bool changed=z!=zoom_;
        zoom_=z;
        setRect(*r);
        if(changed&&view_)view_->resize({0,0,double(r->getWidth()),double(r->getHeight())},z);
        if(changed&&!hostScaleChange_)saveZoom(z);
        return Steinberg::kResultOk;
    }
    Steinberg::tresult PLUGIN_API canResize()override{return Steinberg::kResultTrue;}
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* r)override{
        if(!r)return Steinberg::kInvalidArgument;
        const auto size=rectFor(closestZoom(r->getWidth(),r->getHeight()));
        r->right=r->left+size.getWidth();r->bottom=r->top+size.getHeight();
        return Steinberg::kResultOk;
    }
    Steinberg::tresult PLUGIN_API setContentScaleFactor(ScaleFactor factor)override{
        if(!std::isfinite(factor)||factor<=0)return Steinberg::kInvalidArgument;
        return requestSize(closestZoom(chordsgui::zoomW(preferences_.zoom)*double(factor),
                                       chordsgui::zoomH(preferences_.zoom)*double(factor)),false);
    }
    OBJ_METHODS(PixelEditor,VSTGUIEditor)
    DEFINE_INTERFACES
        DEF_INTERFACE(Steinberg::IPlugViewContentScaleSupport)
    END_DEFINE_INTERFACES(VSTGUIEditor)
    REFCOUNT_METHODS(VSTGUIEditor)
private:
    void setDetached(bool detach){
#if defined(_WIN32)
        if(detach)openDetached();
        else if(detachedWindow_)PostMessageW(detachedWindow_,WM_APP+41,0,0);
#else
        (void)detach;
#endif
    }
    void closeDetached(bool dock){
#if defined(_WIN32)
        if(!detachedWindow_)return;
        const auto page=detachedView_?detachedView_->sequencePage():seq::Page::Sequence;
        if(detachedTimer_){detachedTimer_->stop();detachedTimer_=nullptr;}
        if(detachedView_)detachedView_->cancelGestures();
        detachedView_=nullptr;
        if(detachedFrame_){detachedFrame_->close();detachedFrame_=nullptr;}
        auto hwnd=detachedWindow_;detachedWindow_=nullptr;DestroyWindow(hwnd);
        UnregisterClassW(L"Leia.Sequencer.V4",GetModuleHandleW(nullptr));
        if(dock&&view_)view_->setSequencePage(page==seq::Page::Main?seq::Page::Sequence:page);
#else
        (void)dock;
#endif
    }
#if defined(_WIN32)
    static LRESULT CALLBACK detachedProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
        auto* self=reinterpret_cast<PixelEditor*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(msg==WM_NCCREATE){self=static_cast<PixelEditor*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(self&&(msg==WM_CLOSE||msg==WM_APP+41)){self->closeDetached(msg!=WM_CLOSE);return 0;}
        return DefWindowProcW(hwnd,msg,w,l);
    }
    void openDetached(){
        using namespace VSTGUI;
        if(detachedWindow_||!view_)return;
        auto inst=GetModuleHandleW(nullptr);WNDCLASSW wc{};wc.lpfnWndProc=detachedProc;wc.hInstance=inst;wc.lpszClassName=L"Leia.Sequencer.V4";wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
        RECT size{0,0,chordsgui::zoomW(zoom_),chordsgui::zoomH(zoom_)};
        constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
        AdjustWindowRectEx(&size,style,FALSE,WS_EX_TOOLWINDOW);
        detachedWindow_=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"Leia / Sequencer",style,
            CW_USEDEFAULT,CW_USEDEFAULT,size.right-size.left,size.bottom-size.top,nullptr,nullptr,inst,this);
        if(!detachedWindow_)return;
        const CRect r(0,0,chordsgui::zoomW(zoom_),chordsgui::zoomH(zoom_));
        detachedFrame_=new CFrame(r,nullptr);detachedFrame_->setBitmapInterpolationQuality(BitmapInterpolationQuality::kLow);
        detachedView_=new PixelView(r,*controller_,memory_,revision_,preferences_,zoom_,feedback_,output_,meta_,sequenceClient_,
            request_,edit_,audition_,preset_,[](int){},[this](bool){setDetached(false);});
        if(!detachedFrame_->addView(detachedView_)){detachedView_->forget();detachedView_=nullptr;detachedFrame_->forget();detachedFrame_=nullptr;closeDetached(false);return;}
        if(!detachedFrame_->open(detachedWindow_,PlatformType::kHWND)){detachedFrame_->forget();detachedFrame_=nullptr;detachedView_=nullptr;closeDetached(false);return;}
        detachedView_->setSequencePage(view_->sequencePage(),true);view_->setSequencePage(seq::Page::Main);
        auto* view=detachedView_;detachedTimer_=owned(new CVSTGUITimer([view](CVSTGUITimer*){view->tick();},50,true));
        ShowWindow(detachedWindow_,SW_SHOWNOACTIVATE);
    }
    HWND detachedWindow_=nullptr;VSTGUI::CFrame* detachedFrame_=nullptr;PixelView* detachedView_=nullptr;
    VSTGUI::SharedPointer<VSTGUI::CVSTGUITimer> detachedTimer_;
#endif
    static Steinberg::ViewRect rectFor(int zoom){
        return {0,0,chordsgui::zoomW(zoom),chordsgui::zoomH(zoom)};
    }
    static int closestZoom(double width,double height){
        int best=0;
        double distance=std::numeric_limits<double>::infinity();
        for(int z=0;z<chordsgui::kZoomCount;++z){
            const double candidate=std::hypot((width-chordsgui::zoomW(z))/chordsgui::zoomW(0),
                                             (height-chordsgui::zoomH(z))/chordsgui::zoomH(0));
            if(candidate<distance){best=z;distance=candidate;}
        }
        return best;
    }
    void saveZoom(int zoom){
        if(preferences_.zoom==zoom)return;
        preferences_.zoom=zoom;
        controller_->setDirty(true);
    }
    Steinberg::tresult requestSize(int zoom,bool save){
        if(zoom==zoom_){if(save)saveZoom(zoom);return Steinberg::kResultOk;}
        auto r=rectFor(zoom);
        if(view_&&!plugFrame)return Steinberg::kResultFalse;
        hostScaleChange_=!save;
        const auto result=view_?plugFrame->resizeView(this,&r):onSize(&r);
        hostScaleChange_=false;
        return result;
    }
    Steinberg::Vst::EditController* controller_;
    const MusicalMemory& memory_;
    const unsigned& revision_;
    EditorState& preferences_;
    const FeedbackBank& feedback_;
    const OutputClient& output_;
    const MemoryMeta& meta_;
    std::function<void()> request_;
    std::function<void(const MemoryCommand&)> edit_;
    std::function<bool(const AuditionCommand&)> audition_;
    std::function<void(const EditorModel::Edits&)> preset_;
    int zoom_;
    SequenceEditorClient& sequenceClient_;
    bool hostScaleChange_=false;
    PixelView* view_=nullptr;
    VSTGUI::SharedPointer<VSTGUI::CVSTGUITimer> timer_;
};
}
