#include "SequencePageController.h"
#include <iostream>
#include <cstdlib>
using namespace leia::seq;
using namespace chordsgui;
static void check(bool b){if(!b)std::abort();}
int main(int argc,char** argv){
    Document d;auto id=d.state().edit;
    uint8_t notes[]={60,64,67}, v[]={40,90,110};auto m=makeMemoryItem(notes,v,3,"ABCDEFGHIJKLMNOPQRSTUVWX");
    auto c=Chord::fromMemory(m);check(d.append(id,c));check(d.append(id,{}));check(d.append(id,c));
    check(d.timing(id,0,ppq/2,80,70,false));check(d.timing(id,2,ppq*2,70,0,true));check(d.length(id,{ppq/4,3*ppq}));
    check(d.rename(id,"LONG EXAMPLE NAME 123456"));check(d.insertOccurrence(id,0,3));
    PageState page;SequencePage screen;
    SequencePageController controller;
    for(int metric=0;metric<3;++metric){
        useMetrics(metric);Canvas canvas(kW,kH,R_FACE);
        page.page=Page::Sequence;screen.render(canvas,d,page);
        int x=gM.margin+gM.colPitch+gM.colW/2;
        int y=gM.row0+9*gM.pitch+gM.ctlH/2;auto hit=screen.hit(x,y);check(hit.action==Action::Chord&&hit.index==0);
        page.page=Page::Arrange;screen.render(canvas,d,page);
        int px=gM.margin+gM.colW/2,py=gM.row0+3*gM.pitch+gM.ctlH/2;
        check(screen.hit(px,py).action==Action::Pool);
        controller.press(d,screen,px,py);check(controller.release(d,page,screen,px,py).changed);
        check(page.selectedPool==id&&d.state().edit==id);

    }
    page.page=Page::Sequence;useMetrics(0);Canvas canvas(kW,kH,R_FACE);screen.render(canvas,d,page);
    int x0=gM.margin+gM.colPitch+gM.colW/2,x1=x0+2*gM.colPitch,y=gM.row0+9*gM.pitch+gM.ctlH/2;
    controller.press(d,screen,x0,y);check(controller.release(d,page,screen,x1,y).changed);
    check(d.state().find(id)->steps[2].span==ppq/2);check(d.undo());
    screen.render(canvas,d,page);controller.press(d,screen,x0,y);check(d.rename(id,"UPDATED"));
    check(!controller.release(d,page,screen,x1,y).changed);
    check(controller.capture(d,m));check(d.state().find(id)->steps.back().chord.memory()==m);
    // A copied chord fills a visible future slot; an occupied centre is
    // rejected unless explicitly replacing. Boundary inserts preserve both.
    page.page=Page::Sequence;page.stepPage=0;screen.render(canvas,d,page);
    EditCommand external{};check(d.state().find(id)->steps.size()==4);
    const int outsideX=gM.margin+5*gM.colPitch+gM.colW/2;
    check(SequencePageController::externalCommand(d,screen,c,outsideX,y,false,external));
    check(applyEdit(d,external)&&d.state().find(id)->steps.size()==5);
    screen.render(canvas,d,page);
    check(!SequencePageController::externalCommand(d,screen,c,x0,y,false,external));
    check(SequencePageController::externalCommand(d,screen,c,x0,y,true,external));
    check(applyEdit(d,external)&&d.state().find(id)->steps.size()==5);
    Document restOnly;const auto rid=restOnly.state().edit;
    check(restOnly.insertRest(rid,7,restOnly.revision())&&restOnly.state().find(rid)->steps.size()==8);
    if(argc>1){
        const std::string prefix=argv[1];
        Document empty,large;auto lid=large.state().edit;
        check(large.drop(lid,capacity-1,c,Document::Drop::FillOrExtend,large.revision()));
        for(int metric=0;metric<3;++metric)for(int light=0;light<2;++light){
            useMetrics(metric);Canvas pixels(kW,kH,R_FACE);
            for(int scenario=0;scenario<4;++scenario){
                PageState v;SequencePage renderer;
                v.page=scenario==3?Page::Arrange:Page::Sequence;
                if(scenario==2){v.stepPage=624;v.selectedStep=9998;}
                const Document& doc=scenario==0?empty:scenario==2?large:d;
                renderer.render(pixels,doc,v);
                auto filename=prefix+"/native-"+std::to_string(metric)+"-"+std::to_string(light)+"-"+std::to_string(scenario)+".png";
                check(writeFile(filename,encodePng(pixels,palette(light!=0),kPaletteCount)));
            }
        }
    }
    std::cout<<"PASS: document-backed native SEQ/ARRANGE drawing + hit mapping at three native metrics\n";
}
