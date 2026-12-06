// Native VSTGUI/Cairo drawing and view-event test. No X server or DAW required.
#include "PixelEditor.h"
#include "vstgui/lib/coffscreencontext.h"
#include "vstgui/lib/vstguiinit.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace leia::plugin;
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace VSTGUI;
static void ck(bool value,int line){if(!value){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
class TestController final: public EditController {
public:
    EditorModel::Values values{};
    unsigned begins=0,edits=0,ends=0;
    ParamValue PLUGIN_API getParamNormalized(ParamID id)override{
        return id<values.size()?double(values[id])/EditorModel::maximum(id):0.;
    }
    tresult PLUGIN_API setParamNormalized(ParamID id,ParamValue value)override{
        if(id>=values.size())return kInvalidArgument;
        values[id]=unsigned(std::lround(value*EditorModel::maximum(id)));
        return kResultOk;
    }
    tresult beginEdit(ParamID)override{++begins;return kResultOk;}
    tresult performEdit(ParamID,ParamValue)override{++edits;return kResultOk;}
    tresult endEdit(ParamID)override{++ends;return kResultOk;}
};
int main(){
    VSTGUI::init(nullptr);
    auto memory=std::make_unique<MusicalMemory>();
    memory->resizeSketch(1);memory->sketch[0].count=3;
    for(unsigned i=0;i<3;++i){memory->sketch[0].notes[i]=60+4*i;memory->sketch[0].velocity[i]=100;}
    TestController controller;
    controller.values[2]=1;controller.values[5]=1;controller.values[6]=1;
    controller.values[23]=startIndex(60);controller.values[30]=24;controller.values[34]=16;
    FeedbackBank feedback;OutputClient output;MemoryMeta meta;
    unsigned revision=1;uint64_t checked=0;unsigned frames=0;
    for(bool light:{false,true})for(int z=0;z<chordsgui::kZoomCount;++z){
        EditorState preferences;preferences.light=light;preferences.zoom=z;
        chordsgui::UseSize metrics(chordsgui::kZoomMetrics[z]);
        const int w=chordsgui::zoomW(z),h=chordsgui::zoomH(z),scale=chordsgui::kZoomMult[z];
        auto view=VSTGUI::owned(new PixelView(CRect(0,0,w,h),controller,*memory,revision,preferences,z,
            feedback,output,meta,[]{},[](const MemoryCommand&){},[](const AuditionCommand&){return true;},
            [](const EditorModel::Edits&){},[](int){}));
        auto encoded=renderBitmapOffscreen(CPoint(w,h),1.,[&](CDrawContext& context){
            context.setBitmapInterpolationQuality(BitmapInterpolationQuality::kLow);
            view->draw(&context);
        });
        CHECK(encoded);
        auto* pixels=CBitmapPixelAccess::create(encoded.get());
        CHECK(pixels);
        EditorModel reference(&preferences);reference.zoom=z;reference.light=light;
        reference.update(controller.values,memory.get(),true);
        const auto expected=reference.render();const auto palette=chordsgui::palette(light);
        CHECK(expected.w*scale==w&&expected.h*scale==h);
        unsigned mismatches=0;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            CColor c;CHECK(pixels->setPosition(x,y));pixels->getColor(c);
            const uint32_t rgb=palette[expected.px[size_t(y/scale)*expected.w+x/scale]];
            if(c.red!=uint8_t(rgb>>16)||c.green!=uint8_t(rgb>>8)||c.blue!=uint8_t(rgb)||c.alpha!=255){
                if(!mismatches)std::fprintf(stderr,"first mismatch z%d light%d %d,%d got %u,%u,%u,%u expected %06x\n",z,light,x,y,c.red,c.green,c.blue,c.alpha,rgb);
                ++mismatches;
            }
            ++checked;
        }
        pixels->forget();
        CHECK(mismatches==0);++frames;
    }
    std::printf("PASS: %u VSTGUI/Cairo offscreen frames, %llu exact RGBA pixels across six zooms and both palettes\n",frames,(unsigned long long)checked);
    VSTGUI::exit();
}
