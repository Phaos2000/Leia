#include <windows.h>
#include <cstdio>
#include <vector>
#include <algorithm>
#include "ChordsGui.h"
#include "NativeIndexedBitmap.h"
#include "vstgui/lib/vstguiinit.h"
using namespace VSTGUI;
using namespace leia::plugin;
using namespace chordsgui;
static void oldFill(CBitmapPixelAccess& p,const Canvas& c,const uint32_t* pal){
    for(size_t i=0;i<c.px.size();++i){
        auto rgb=pal[c.px[i]];
        p.setColor(CColor(uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb),255));
        if(i+1<c.px.size())++p;
    }
}
static std::vector<uint8_t> capture(CBitmapPixelAccess& p){
    auto* a=p.getPlatformBitmapPixelAccess();
    size_t width=size_t(p.getBitmapWidth())*4;
    std::vector<uint8_t> out(width*p.getBitmapHeight());
    for(unsigned y=0;y<p.getBitmapHeight();++y)
        memcpy(out.data()+width*y,a->getAddress()+size_t(y)*a->getBytesPerRow(),width);
    return out;
}
static unsigned long long cycles(){unsigned long long v=0; QueryThreadCycleTime(GetCurrentThread(),&v); return v;}
int main(){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
    VSTGUI::init(GetModuleHandleW(nullptr));
    for(bool light:{false,true})for(int w:{641,960}){
        Canvas c(w,479);const auto* pal=palette(light);
        for(size_t i=0;i<c.px.size();++i)c.px[i]=uint8_t((i*7+i/23)%kPaletteCount);
        std::vector<uint8_t> reference;
        for(int trial=0;trial<5;++trial)for(int mode=0;mode<2;++mode){
            unsigned long long fillCycles=0,totalCycles=0;
            for(int i=0;i<100;++i){
                auto start=cycles();
                auto bitmap=owned(new CBitmap(CPoint(c.w,c.h)));
                auto* p=CBitmapPixelAccess::create(bitmap.get());
                if(!p)return 2;
                auto f=cycles();
                if(mode){if(!fillNativeIndexed<kPaletteCount>(*p,c.px.data(),c.w,c.h,pal))return 3;}
                else oldFill(*p,c,pal);
                fillCycles+=cycles()-f;
                p->forget();
                totalCycles+=cycles()-start;
                if(i==0){
                    p=CBitmapPixelAccess::create(bitmap.get()); if(!p)return 4;
                    auto bytes=capture(*p);p->forget();
                    if(reference.empty())reference=bytes;
                    else if(bytes!=reference){puts("PIXEL MISMATCH");return 5;}
                }
            }
            printf("BITMAP light=%d w=%d trial=%d mode=%d fill=%llu total=%llu\n",light,w,trial,mode,fillCycles,totalCycles);
        }
    }
    puts("PASS native WIC pixels identical");
    VSTGUI::exit();CoUninitialize();return 0;
}
