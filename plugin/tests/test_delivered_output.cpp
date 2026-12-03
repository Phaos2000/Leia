#include "EditorModel.h"
#include <cstdio>
#include <cstdlib>
using namespace leia;
using namespace leia::plugin;
using namespace chordsgui;
static void ck(bool ok,int line){if(!ok){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
int main(){
    ShortDeliveryLedger ledger;
    CHECK(ledger.pitches().empty());
    auto note=[](unsigned status,unsigned pitch,unsigned v){return status|(pitch<<8)|(v<<16);};
    ledger.accept(note(0x90,60,100));ledger.accept(note(0x91,60,100));ledger.accept(note(0x90,67,100));
    CHECK(ledger.pitches().has(60)&&ledger.pitches().has(67));
    ledger.accept(note(0x80,60,0));CHECK(ledger.pitches().has(60));
    ledger.accept(note(0xB1,64,127));ledger.accept(note(0xB1,121,0));CHECK(ledger.pitches().has(60));
    ledger.accept(note(0x91,60,0));CHECK(!ledger.pitches().has(60)&&ledger.pitches().has(67));
    ledger.accept(note(0xB0,123,0));CHECK(ledger.pitches().empty());
    ledger.accept(note(0x90,0,100));ledger.accept(note(0x9F,127,100));
    CHECK(ledger.pitches().has(0)&&ledger.pitches().has(127));
    ledger.accept(note(0xBF,120,0));CHECK(!ledger.pitches().has(127)&&ledger.pitches().has(0));
    ledger.accept(255);CHECK(ledger.pitches().empty());
    OutputPublication publication;
    OutputSnapshot snap{};PitchSet pitches{};pitches.set(60);pitches.set(67);
    CHECK(publication.read(snap)&&!snap.available&&snap.epoch);
    const auto first=publication.beginBlock();
    publication.publish(first,pitches,false);CHECK(publication.read(snap)&&!snap.available);
    publication.publish(first,pitches,true);CHECK(publication.read(snap)&&snap.available&&snap.pitches==pitches);
    pitches.set(60,false);publication.publish(first,pitches,false);
    CHECK(publication.read(snap)&&snap.available&&snap.pitches==pitches);
    const auto previous=snap;
    publication.invalidate();CHECK(publication.read(snap)&&!snap.available&&snap.epoch>previous.epoch);
    publication.publish(first,pitches,true);CHECK(publication.read(snap)&&!snap.available);
    const auto second=publication.beginBlock();
    publication.publish(second,pitches,false);CHECK(publication.read(snap)&&!snap.available);
    publication.publish(second,{},true);CHECK(publication.read(snap)&&snap.available&&snap.pitches.empty());
    OutputClient client;
    OutputRequest req{},next{};
    CHECK(client.request(100,req)&&!client.request(150,next));
    CHECK(client.receive({req,previous},155));CHECK(client.snapshot(156).available);
    CHECK(client.request(200,next));CHECK(!client.receive({req,previous},201));
    OutputSnapshot unavailable{};unavailable.epoch=second;
    CHECK(client.receive({next,unavailable},202));CHECK(!client.snapshot(203).available);
    CHECK(client.request(210,next));CHECK(!client.receive({next,previous},211));
    CHECK(!client.snapshot(500).available);
    CHECK(client.request(501,next));CHECK(client.receive({next,snap},502));CHECK(client.snapshot(503).available);
    CHECK(!client.snapshot(752).available);
    client.reset();CHECK(!client.receive({next,snap},755)&&!client.snapshot(755).available);
    EditorModel model;EditorModel::Values values{};
    values[2]=1;values[5]=1;values[6]=1;values[23]=startIndex(60);values[30]=24;values[34]=16;
    CHECK(model.update(values,nullptr,true));
    const auto selected=model.view.selKey;const auto sent=model.view.sent;
    OutputSnapshot visible{};visible.epoch=1;visible.generation=1;visible.available=1;visible.pitches.set(60);visible.pitches.set(67);
    CHECK(model.setOutput(visible));model.update(values,nullptr,true);
    CHECK(model.view.outputPitchesKnown&&model.view.outputPitches.size()==2&&model.view.selKey==selected&&model.view.sent==sent);
    for(int size=0;size<kMetricsCount;++size){
        UseSize use(size);
        auto width=layout(model.view).vfd.x+layout(model.view).vfd.w-kPanelTextDx-(cellX(4)+kPanelTextDx+gM.modeTextDx);
        CHECK(outputPitchLabel(model.view,width).find("OUT:")==0);
        View all=model.view;all.outputPitches.clear();
        for(unsigned i=0;i<128;++i)all.outputPitches.push_back("C#4");
        auto label=outputPitchLabel(all,width);
        CHECK(textW(label)<=width&&label.find('+')!=std::string::npos);
        all.outputPitches.clear();CHECK(outputPitchLabel(all,width)=="OUT: --");
        all.outputPitchesKnown=false;CHECK(outputPitchLabel(all,width)=="OUT: ?");
    }
    CHECK(model.setOutput({}));model.update(values,nullptr,true);CHECK(!model.view.outputPitchesKnown&&model.view.selKey==selected);
    std::puts("PASS: accepted short MIDI ledger, output lifecycle and stale reply negative controls, independent editor OUT, all native widths");
}