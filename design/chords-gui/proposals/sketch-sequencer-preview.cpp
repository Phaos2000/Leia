// Design-only native pixel render v2. No production build dependency.
#include "ChordsGui.h"
#include <stdexcept>
#include <iostream>
using namespace chordsgui;
static int padx(){return gM.boxTextDx;}
static int pady(){return std::max(2,gM.gap/2);}
static int texts=0, ellipses=0; static std::vector<Rect> textZones;
// Every text label is checked against its actual containing rectangle, including
// the full font box (descenders), every native size and both themes.
static void text(Canvas& c,Rect a,const std::string& s,uint8_t col=R_TEXT,bool centered=true,int scale=1,bool allowEllipsis=false){
    const int room=a.w-2*padx(); bool ellipsis=false; const auto count=glyphs(s).size(); const auto shown=allowEllipsis?fittedGlyphCount(count,room,scale,ellipsis):count; if(shown<count&&!ellipsis)throw std::runtime_error("silent truncated label"); if(ellipsis)++ellipses; const int W=glyphsW(shown,scale), H=gM.fontH*scale;
    if(a.x<0||a.y<0||a.x+a.w>c.w||a.y+a.h>c.h||a.w<W+2*padx()||a.h<H+2*pady()){
        std::cerr<<"PADDING FAIL: "<<gM.name<<" "<<s<<" in "<<a.w<<"x"<<a.h<<" needs "<<W+2*padx()<<"x"<<H+2*pady()<<"\n";
        throw std::runtime_error("padding");
    }
    const int x=centered?a.x+(a.w-W)/2:a.x+padx(),y=a.y+(a.h-H)/2;
    Rect zone{x-padx(),y-pady(),W+2*padx(),H+2*pady()}; for(const auto& z:textZones)if(zone.x<z.x+z.w&&z.x<zone.x+zone.w&&zone.y<z.y+z.h&&z.y<zone.y+zone.h)throw std::runtime_error("overlapping label padding");textZones.push_back(zone); if(drawText(c,x,y,s,col,allowEllipsis?room:-1,scale)!=W)throw std::runtime_error("text width");
    ++texts;
}
static void button(Canvas& c,Rect r,const std::string& s,bool on=false){
    drawBevel(c,r,on,true);text(c,r,s,on?R_TEXT:R_TEXT);
}
static std::string num(int n){auto s=std::to_string(n);return std::string(4-s.size(),'0')+s;}
static void draw(bool light,int metrics,const std::string& dir){
    useMetrics(metrics);textZones.clear();Canvas c(kW,kH,R_FACE);
    const int m=gM.margin,gap=gM.gap,p=gM.pitch,w=gM.colW,h=gM.ctlH;
    auto x=[&](int i){return m+i*gM.colPitch;};
    auto row=[&](int n){return gM.row0+n*p;};
    auto box=[&](int i,int n,int r,int height=1){return Rect{x(i),row(r),n*gM.colPitch-gap,height*p-gap};};
    c.fill({0,0,c.w,gM.headH},R_HEAD);c.hline(0,gM.headH,c.w,R_LINE);
    drawIcon(c,m,gM.iconY,1,gM.titleIcon);
    // Same title typography as main; validate its full glyph box.
    text(c,{gM.titleX-padx(),0,x(10)-gM.titleX-gap,gM.headH},"LEIA / SKETCH SEQUENCER",R_HEAD_TEXT,false,gM.titleScale);
    button(c,{x(10),gM.titleBtnY,2*gM.colPitch-gap,h},"POP OUT");
    button(c,box(0,2,0),"MAIN");button(c,box(2,2,0),"PLAY",true);
    button(c,box(4,2,0),"STOP");button(c,box(6,2,0),"REWIND");
    button(c,box(8,2,0),"LOOP: ON",true);button(c,box(10,2,0),"FOLLOW",true);
    button(c,box(0,4,1),"CLOCK: INTERNAL");button(c,box(4,2,1),"120 BPM");
    button(c,box(6,2,1),"STEP: 1/4");button(c,box(8,2,1),"UNDO");button(c,box(10,2,1),"REDO");
    button(c,box(0,4,2),"LENGTH: 0005-0040");button(c,box(4,4,2),"LOOP: 0009-0020");
    button(c,box(8,4,2),"GOTO: 0014 / 0048");
    const char* names[]={"Cmaj7","Am7","Dm9","G7","Em7","Fmaj7","Bbmaj7","G7(b9,#11)"};
    const int scrollWidth=std::max(3,gM.scrollT-2);
    // Eight step columns; repeated lane labels remain pinned in col 0.
    // Each group has eight row pitches, so no dense tiny text in cards.
    for(int group=0;group<3;++group){
        const int b=3+8*group,first=group*8+1;
        auto label=[&](int n,int height,const char* s){auto r=box(0,1,n,height);r.w-=scrollWidth+gap;text(c,r,s,R_TEXT_DIM,false);};
        label(b,1,"LENGTH"); label(b+1,1,"LOOP"); label(b+2,1,"STEP");
        label(b+3,1,"CHORD"); label(b+4,2,"VEL"); label(b+6,1,"DUR"); label(b+7,1,"GATE");        // Continuous range ribbons: one for active length, one for loop. A
        // filled handle at each true boundary; short tails indicate offscreen continuation.
        Rect length=box(1,8,b),loop=box(1,8,b+1);drawBevel(c,length,true,true);drawBevel(c,loop,true,true);
        const int sp=std::max(1,pady());
        auto ribbon=[&](Rect rr,int lo,int hi,uint8_t colour){ int yy=rr.y+rr.h/2;
            int a=std::max(lo,first),z=std::min(hi,first+7);if(a>z)return;
            int ax=x(1+a-first)+padx(),zx=x(1+z-first)+w-padx()-1;
            if(a!=lo)ax=rr.x+padx();if(z!=hi)zx=rr.x+rr.w-padx()-1;
            c.hline(ax,yy,zx-ax+1,colour);
            if(a==lo)c.fill({ax,yy-sp,sp+1,sp*2+1},colour);
            if(z==hi)c.fill({zx-sp,yy-sp,sp+1,sp*2+1},colour);
        };
        ribbon(length,5,40,R_TEXT_DIM);
        ribbon(loop,9,20,R_ACCENT);
        for(int i=0;i<8;++i){
            const int step=first+i;
            const bool selected=step==14,playing=step==19,muted=step==22;
            Rect idx=box(i+1,1,b+2),ch=box(i+1,1,b+3);
            Rect vel=box(i+1,1,b+4,2),dur=box(i+1,1,b+6),gate=box(i+1,1,b+7);
            // Number is the live playhead target, not a second selected chord.
            drawBevel(c,idx,playing,true);
            if(playing)c.fill(inset(idx,2),R_DISP_MID);
            text(c,idx,num(step)+(muted?" M":""),playing?R_DISP_BG:R_TEXT_DIM);
            drawBevel(c,ch,selected,true);
            text(c,ch,names[i],muted?R_TEXT_DIM:R_TEXT,true,1,true);
            if(selected)c.frame(ch,R_ACCENT);
            // Vertical velocity fader entirely inside a dedicated lane; no overprinted text.
            drawBevel(c,vel,true,true);
            Rect v{vel.x+padx(),vel.y+pady(),vel.w-2*padx(),vel.h-2*pady()};
            const int value=68+(step*13)%55;
            const int barW=std::max(2,v.w/3),barX=v.x+(v.w-barW)/2;
            c.fill({barX,v.y,barW,v.h},R_DISP_OFF);
            const int filled=v.h*value/127;
            if(filled)c.fill({barX,v.y+v.h-filled,barW,filled},muted?R_TEXT_DIM:R_DISP_MID); if(filled)c.hline(barX,v.y+v.h-filled,barW,R_TEXT);
            if(selected)c.frame(vel,R_ACCENT);
            drawBevel(c,dur,false,true);text(c,dur,step==14?"1/2":"1/4",R_TEXT);
            // Gate is a distinct horizontal bar with an inset grip, never a text overlap.
            drawBevel(c,gate,true,true);
            Rect g{gate.x+padx(),gate.y+pady(),gate.w-2*padx(),gate.h-2*pady()};
            c.fill(g,R_DISP_OFF);
            int gateValue=step==14?50:90;
            if(gateValue)c.fill({g.x,g.y,g.w*gateValue/100,g.h},muted?R_TEXT_DIM:R_DISP_MID); c.vline(g.x+g.w*gateValue/100-1,g.y,g.h,R_TEXT);

        }
    }
    // Inspector is for exact numerical values, not all possible actions.
    // Context menu and existing shortcuts handle copy/delete/range operations.
    auto field=[&](int r,const char* s,bool on=false){button(c,box(9,3,r),s,on);};
    text(c,box(9,3,4),"STEP 0014",R_TEXT_DIM,false);
    field(5,"Fmaj7");
    text(c,box(9,3,7),"VELOCITY",R_TEXT_DIM,false);
    field(8,"PEAK: 85");field(9,"SCALE: 100%");
    text(c,box(9,3,11),"TIMING",R_TEXT_DIM,false);
    field(12,"DURATION: 1/2");field(13,"GATE: 50%");field(14,"MUTE: OFF");
    field(16,"AUDITION");
    text(c,box(9,3,18),"NAVIGATION",R_TEXT_DIM,false);
    field(19,"PAGE UP");field(20,"PAGE DOWN");
    text(c,box(9,3,22),"24 OF 48 VISIBLE",R_TEXT_DIM,false);
    // Vertical scroll strip is reserved adjacent to the lane labels; it cannot cover text.
    Rect track{x(0)+w-scrollWidth,row(3),scrollWidth,row(27)-row(3)-gap};
    c.fill(track,R_FACE_LO);c.fill({track.x,track.y,track.w,track.h/2},R_TEXT_DIM);    text(c,box(0,12,27),"LATEST: PLAYING 0019  |  LOOP 0009-0020",R_TEXT,false);
    text(c,box(0,12,28),"HINT: DRAG CHORDS, VELOCITY, GATE OR RANGE HANDLES",R_TEXT_DIM,false);
    auto file=dir+"/sequencer-"+(light?"light":"dark")+"-"+gM.name+".png";
    if(!writeFile(file,encodePng(c,palette(light),kPaletteCount)))throw std::runtime_error("write");
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    try{
        for(int i=0;i<3;++i){draw(false,i,argv[1]);draw(true,i,argv[1]);}
        std::cout<<"PADDING PASS: "<<texts<<" labels, "<<ellipses<<" deliberate ellipses, six native renders\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
