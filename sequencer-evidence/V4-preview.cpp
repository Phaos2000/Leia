// Design-only render candidate. In the Leia project, include the real
// ChordsGui.h; local geometry proof uses a deliberately separate API shim.
#include "ChordsGui.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
using namespace chordsgui;
namespace {
int labelCount=0, ellipses=0;
std::vector<Rect> zones;
int px(){return gM.boxTextDx;}
int py(){return std::max(2,gM.gap/2);}
int X(int col){return gM.margin+col*gM.colPitch;}
int Y(int r){return gM.row0+r*gM.pitch;}
Rect cell(int col,int cols,int row,int rows=1){
    return {X(col),Y(row),cols*gM.colPitch-gM.gap,rows*gM.pitch-gM.gap};
}
void label(Canvas& c,Rect a,const std::string& s,uint8_t color=R_TEXT,
           bool centered=true,int scale=1,bool shorten=false){
    int room=a.w-2*px();bool ellipsis=false;
    auto count=glyphs(s).size();
    auto shown=shorten?fittedGlyphCount(count,room,scale,ellipsis):count;
    if(shown<count&&!ellipsis)throw std::runtime_error("silent clipping: "+s);
    if(ellipsis)++ellipses;
    int W=glyphsW(shown,scale),H=gM.fontH*scale;
    if(a.x<0||a.y<0||a.x+a.w>c.w||a.y+a.h>c.h||
       W+2*px()>a.w||H+2*py()>a.h)throw std::runtime_error("padding: "+s);
    int x=centered?a.x+(a.w-W)/2:a.x+px(),y=a.y+(a.h-H)/2;
    Rect zone{x-px(),y-py(),W+2*px(),H+2*py()};
    for(auto z:zones)if(zone.x<z.x+z.w&&z.x<zone.x+zone.w&&zone.y<z.y+z.h&&z.y<zone.y+zone.h)
        throw std::runtime_error("overlap: "+s);
    zones.push_back(zone);
    if(drawText(c,x,y,s,color,shorten?room:-1,scale)!=W)throw std::runtime_error("glyph width: "+s);
    ++labelCount;
}
void btn(Canvas& c,Rect r,const std::string& s,bool on=false,bool enabled=true,
         bool shorten=false){
    drawBevel(c,r,on,enabled);
    label(c,r,s,enabled?R_TEXT:R_TEXT_DIM,true,1,shorten);
}
void header(Canvas& c,const char* page,bool detached=false){
    zones.clear();
    c.fill({0,0,c.w,gM.headH},R_HEAD);c.hline(0,gM.headH,c.w,R_LINE);
    drawIcon(c,gM.margin,gM.iconY,1,gM.titleIcon);
    label(c,{gM.titleX-px(),0,X(10)-gM.titleX-gM.gap,gM.headH},
          std::string("LEIA / ")+page,R_HEAD_TEXT,false,gM.titleScale);
    btn(c,{X(10),gM.titleBtnY,2*gM.colPitch-gM.gap,gM.ctlH},detached?"DOCK":"POP OUT");
}
void transport(Canvas& c,const std::string& mode){
    btn(c,cell(0,2,0),"MAIN");btn(c,cell(2,2,0),"SEQ",mode=="SEQ");
    btn(c,cell(4,2,0),"ARRANGE",mode=="ARRANGE");
    btn(c,cell(6,2,0),mode=="SEQ"?"PLAY SEQ":"PLAY ARR",true);
    btn(c,cell(8,2,0),"STOP");btn(c,cell(10,2,0),"REWIND");
}
void footer(Canvas& c,const std::string& latest,const std::string& hint){
    label(c,cell(0,12,25),latest,R_TEXT,false);
    label(c,cell(0,12,26),hint,R_TEXT_DIM,false);
}
struct Step {const char* name;const char* span;int vel,gate;bool mute=false,rest=false;};
const Step demo[]={
    {"Cmaj7","1/4",94,90},{"Am7","1/4",92,90},{"Dm9","1/4",108,80},{"G7","1/4",86,90},
    {"REST","1/4",0,0,false,true},{"Fmaj7","1/4",85,50},{"Bbmaj7","1/4",112,75},{"G7(b9,#11)","1/4",97,90},
    {"Em7","1/4",99,90},{"A7","1/4",104,85},{"Dm7","1/4",82,60,true},{"G7","1/4",98,90},
    {"Cmaj7","1/8",87,90},{"Am7","3/8",92,90},{"Dm9","1/4",104,90},{"G7","1/4",99,90},
};
// Ordinal geometry, with each cell's fractional coverage computed from its
// authored span. Never infer musical time from pixel width or rounded bar count.
constexpr int ppq=960;
int spanTicks(int ordinal){
    return ordinal==13?ppq/2:ordinal==14?ppq*3/2:ppq;
}
int startTick(int ordinal){
    int t=0;for(int i=1;i<ordinal;++i)t+=spanTicks(i);return t;
}
std::string position(int ordinal,bool stress){
    int tick=startTick(ordinal),bar=tick/(4*ppq)+1,beat=(tick/ppq)%4+1,sub=tick%ppq;
    if(stress)bar+=9995;
    std::string label=std::to_string(bar)+"."+std::to_string(beat);
    if(sub)label+="."+std::to_string(sub);
    return label;
}
void ribbon(Canvas& c,Rect rail,int first,int lo,int hi,uint8_t col){
    drawBevel(c,rail,true,true);
    int y=rail.y+rail.h/2,d=std::max(1,py());
    for(int i=0;i<8;++i){
        int ordinal=first+i,begin=startTick(ordinal),end=begin+spanTicks(ordinal);
        int a=std::max(begin,lo),b=std::min(end,hi);
        if(a>=b)continue;
        int left=X(1+i)+px(),width=gM.colW-2*px()-1;
        int x0=left+(a-begin)*width/(end-begin);
        int x1=left+(b-begin)*width/(end-begin);
        c.hline(x0,y,x1-x0+1,col);
        // Bridge cell gaps only if section continues across the boundary.
        if(b==end&&b<hi&&i<7)c.hline(x1,y,X(i+2)+px()-x1+1,col);
        if(a==lo)c.fill({x0,y-d,d+1,2*d+1},col);
        if(b==hi)c.fill({std::max(x0,x1-d),y-d,std::min(d+1,x1-x0+1),2*d+1},col);
    }
}
void meter(Canvas& c,Rect r,int value,int max,bool vertical,bool dim){
    drawBevel(c,r,true,true);
    Rect a{r.x+px(),r.y+py(),r.w-2*px(),r.h-2*py()};
    if(a.w<=0||a.h<=0)throw std::runtime_error("meter padding");
    uint8_t col=dim?R_TEXT_DIM:R_DISP_MID;
    if(vertical){
        int w=std::max(2,a.w/3),x=a.x+(a.w-w)/2;
        c.fill({x,a.y,w,a.h},R_DISP_OFF);
        int h=a.h*value/max;
        if(h){c.fill({x,a.y+a.h-h,w,h},col);c.hline(x,a.y+a.h-h,w,R_TEXT);}
    }else{
        c.fill(a,R_DISP_OFF);int w=a.w*value/max;
        if(w){c.fill({a.x,a.y,w,a.h},col);c.vline(a.x+w-1,a.y,a.h,R_TEXT);}
    }
}
void seq(Canvas& c,bool maxLabels,bool partial=false){
    const int lengthStart=partial?ppq+ppq/2:0,lengthEnd=partial?13*ppq+ppq/2:16*ppq;
    const int loopStart=4*ppq,loopEnd=partial?11*ppq+ppq/4:12*ppq;
    header(c,"SEQ");transport(c,"SEQ");
    btn(c,cell(0,2,1),maxLabels?"SEQ: 9999":"SEQ: 2");
    btn(c,cell(2,4,1),maxLabels?"NAME: ABCDEFGHIJKLMNOPQRSTUVWX":"NAME: VERSE");
    btn(c,cell(6,2,1),"NEW");btn(c,cell(8,2,1),"MENU");
    btn(c,cell(10,1,1),"UNDO");btn(c,cell(11,1,1),"REDO",false,false);
    btn(c,cell(0,2,2),partial?"BARS: CUSTOM":"BARS: AUTO 4");btn(c,cell(2,2,2),"METER: 4/4");
    btn(c,cell(4,2,2),"STEP: 1/4");btn(c,cell(6,2,2),maxLabels?"CLOCK: MIDI IN":"CLOCK: INTERNAL");
    btn(c,cell(8,2,2),"120.0 BPM");btn(c,cell(10,2,2),"LOOP: ON",true);
    btn(c,cell(0,4,3),maxLabels?"LENGTH: 9999.4 - 9999.4":partial?"LENGTH: 1.2.480 - 4.2.480":"LENGTH: 1.1 - 5.1");
    btn(c,cell(4,4,3),maxLabels?"LOOP: 9999.4 - 9999.4":partial?"LOOP: 2.1 - 3.4.240":"LOOP: 2.1 - 4.1");
    btn(c,cell(8,1,3),"<",false,maxLabels);btn(c,cell(9,2,3),maxLabels?"PAGE 625/625":"PAGE 1/1");
    btn(c,cell(11,1,3),">",false,false);
    btn(c,cell(0,3,4),maxLabels?"GOTO STEP: 9999":"GOTO STEP: 6");
    btn(c,cell(3,3,4),maxLabels?"GOTO BAR: 9999":"GOTO BAR: 2");
    btn(c,cell(6,2,4),"FOLLOW: ON",true);
    label(c,cell(8,4,4),maxLabels?"PLAYING: SEQ 9999":"PLAYING: SEQ 2",R_DISP_MID);
    for(int group=0;group<2;++group){
        int b=5+10*group,first=group*8+1;
        for(auto [r,s,h]:std::vector<std::tuple<int,const char*,int>>{
            {b,"LENGTH",1},{b+1,"LOOP",1},{b+2,"STEP",1},{b+3,"POS",1},{b+4,"CHORD",1},
            {b+5,"VEL",3},{b+8,"SPAN",1},{b+9,"GATE",1}})
            label(c,cell(0,1,r,h),s,R_TEXT_DIM,false);
        ribbon(c,cell(1,8,b),first,lengthStart,lengthEnd,R_TEXT_DIM);
        ribbon(c,cell(1,8,b+1),first,loopStart,loopEnd,R_ACCENT);
        for(int i=0;i<8;++i){
            int ordinal=first+i;auto s=demo[ordinal-1];bool selected=ordinal==6,playing=ordinal==10;
            bool outside=startTick(ordinal)<lengthStart||startTick(ordinal)>=lengthEnd;
            Rect idx=cell(i+1,1,b+2),ch=cell(i+1,1,b+4);
            drawBevel(c,idx,playing,true);if(playing)c.fill(inset(idx,2),R_DISP_MID);
            label(c,idx,std::to_string(maxLabels?9983+ordinal:ordinal)+(outside?" OUT":s.mute?" M":""),playing?R_DISP_BG:R_TEXT_DIM);
            label(c,cell(i+1,1,b+3),position(ordinal,maxLabels),R_TEXT_DIM,true,1,true);
            drawBevel(c,ch,selected,true);label(c,ch,s.name,outside?R_TEXT_DIM:R_TEXT,true,1,true);if(selected)c.frame(ch,R_ACCENT);
            meter(c,cell(i+1,1,b+5,3),s.vel,127,true,s.mute||s.rest||outside);
            btn(c,cell(i+1,1,b+8),s.span);
            meter(c,cell(i+1,1,b+9),s.gate,100,false,s.mute||s.rest||outside);
        }
    }
    auto f=[&](int r,const std::string& s){btn(c,cell(9,3,r),s);};
    label(c,cell(9,3,5),maxLabels?"STEP 9999":"STEP 6",R_TEXT_DIM,false);
    f(6,maxLabels?"ABCDEFGHIJKLMNOPQRSTUVWX":"Fmaj7");
    label(c,cell(9,3,7),maxLabels?"POS: 9999.4.960":"POS: 2.2",R_TEXT_DIM,false);
    label(c,cell(9,3,8),"VELOCITY",R_TEXT_DIM,false);
    f(9,"PEAK: 85");f(10,"SCALE: 100%");f(11,"SPAN: 1/4");f(12,"GATE: 50%");f(13,"MUTE: OFF");
    f(14,"AUDITION");f(16,"EDIT...");f(18,"CLEAR TO REST");f(19,"INSERT REST");
    footer(c,"LATEST: EDITING SEQ 2 / PLAYING SEQ 2 / STEP 10",partial?"HINT: OUT = ONSET OUTSIDE LENGTH; STEPS REMAIN EDITABLE":"HINT: DRAG TO INSERT; FILL REST WITHOUT SHIFTING TIME");
}
void arrange(Canvas& c,bool maxLabels){
    header(c,"ARRANGE");transport(c,"ARRANGE");
    label(c,cell(0,4,1),"SEQUENCE POOL",R_TEXT_DIM,false);
    btn(c,cell(4,2,1),"NEW SEQ");btn(c,cell(6,2,1),"EDIT SEQ");
    btn(c,cell(8,2,1),"DUPLICATE");btn(c,cell(10,2,1),"MENU");
    label(c,cell(0,4,2),maxLabels?"POOL: 9999 SEQUENCES":"POOL: 4 SEQUENCES",R_TEXT_DIM,false);
    btn(c,cell(4,1,2),"<",false,maxLabels);btn(c,cell(5,2,2),maxLabels?"PAGE 834/834":"PAGE 1/1");
    btn(c,cell(7,1,2),">",false,false);btn(c,cell(8,4,2),maxLabels?"GOTO SEQ: 9999":"GOTO SEQ: 2");
    const char* names[]={"INTRO","VERSE","CHORUS","ENDING"};
    const int bars[]={4,8,4,2};
    for(int j=0;j<12;++j){
        int col=2*(j%6),b=3+3*(j/6);bool used=j<4,sel=j==1;
        Rect a=cell(col,2,b,3);
        if(used)drawBevel(c,a,sel,true);
        if(used){
            label(c,cell(col,2,b),std::string("SEQ ")+std::to_string(maxLabels?9996+j:j+1));
            label(c,cell(col,2,b+1),maxLabels?"ABCDEFGHIJKLMNOPQRSTUVWX":names[j],R_TEXT,true,1,true);
            label(c,cell(col,2,b+2),std::to_string(bars[j])+" BARS",R_TEXT_DIM);
        }
        if(sel)c.frame(a,R_ACCENT);
    }
    label(c,cell(0,4,9),"ARRANGEMENT",R_TEXT_DIM,false);
    btn(c,cell(4,1,9),"<",false,maxLabels);btn(c,cell(5,2,9),maxLabels?"PAGE 834/834":"PAGE 1/1");
    btn(c,cell(7,1,9),">",false,false);btn(c,cell(8,4,9),maxLabels?"GOTO BLOCK: 9999":"GOTO BLOCK: 2");
    int order[]={1,2,3,2,4},repeat[]={1,2,1,1,1};
    for(int j=0;j<12;++j){
        int col=2*(j%6),b=10+4*(j/6);bool used=j<5,sel=j==1,playing=j==2;
        Rect a=cell(col,2,b,4);
        if(used||j==5)drawBevel(c,a,sel,true);
        if(used){
            auto id=order[j]-1;
            label(c,cell(col,2,b),std::string("SEQ ")+std::to_string(maxLabels?9996+id:id+1),playing?R_DISP_ON:R_TEXT);
            label(c,cell(col,2,b+1),maxLabels?"ABCDEFGHIJKLMNOPQRSTUVWX":names[id],R_TEXT,true,1,true);
            label(c,cell(col,2,b+2),maxLabels?"REPEAT: 9999":"REPEAT: "+std::to_string(repeat[j]));
            label(c,cell(col,2,b+3),std::to_string(bars[id]*repeat[j])+" BARS",R_TEXT_DIM);
        }else if(j==5){
            label(c,cell(col,2,b+1),"+ APPEND",R_TEXT);
            label(c,cell(col,2,b+2),"DROP SEQ",R_TEXT_DIM);
        }
        if(sel)c.frame(a,R_ACCENT);
    }
    label(c,cell(0,4,18),maxLabels?"SELECTED BLOCK: 9999":"SELECTED BLOCK: 2",R_TEXT_DIM,false);
    btn(c,cell(4,4,18),maxLabels?"SEQ: 9999":"SEQ: 2");
    btn(c,cell(8,4,18),maxLabels?"REPEAT: 9999":"REPEAT: 2");
    btn(c,cell(0,4,19),"EDIT BLOCK SEQ");btn(c,cell(4,4,19),"MAKE INDEPENDENT");btn(c,cell(8,4,19),"REMOVE BLOCK");
    btn(c,cell(0,4,20),"LOOP ARR: OFF");label(c,cell(4,4,20),maxLabels?"TOTAL: 99999999 BARS":"TOTAL: 34 BARS");
    label(c,cell(8,4,20),maxLabels?"PLAYING: BLOCK 9999":"PLAYING: BLOCK 3",R_DISP_MID);
    footer(c,"LATEST: BLOCK 2 REFERENCES SEQ 2, REPEAT 2","HINT: DROP ON BLOCK TO REPLACE; DROP BETWEEN TO INSERT");
}
void capture(Canvas& c,bool maxLabels){
    header(c,"MAIN CAPTURE STRIP");
    label(c,cell(0,12,0),"DESIGN-ONLY CAPTURE STRIP (NOT THE FULL MAIN PAGE)",R_TEXT_DIM);
    btn(c,cell(0,2,2),maxLabels?"SEQ: 9999":"SEQ: 2");
    btn(c,cell(2,2,2),maxLabels?"ADD TO SEQ 9999":"ADD TO SEQ 2",true);
    btn(c,cell(4,2,2),"OPEN SEQ");btn(c,cell(6,2,2),"PREV");btn(c,cell(8,2,2),"NEXT");
    btn(c,cell(10,1,2),"UNDO");btn(c,cell(11,1,2),"REDO",false,false);
    btn(c,cell(0,1,3),"<",false,false);
    for(int i=0;i<8;++i)btn(c,cell(i+1,1,3),demo[i].name,false,true,true);
    btn(c,cell(9,1,3),">");label(c,cell(10,2,3),maxLabels?"PAGE 1250/1250":"PAGE 1/2",R_TEXT_DIM);
    label(c,cell(0,12,5),"CAPTURE CANDIDATE: Fmaj7 / DESTINATION: SEQ 2",R_TEXT,false);
    label(c,cell(0,12,6),"LATEST: ADDED Fmaj7 TO SEQ 2, STEP 6",R_TEXT_DIM,false);
}
void draw(const std::string& dir,int metric,bool light,int page,bool maxLabels){
    useMetrics(metric);Canvas c(kW,kH,R_FACE);
    if(page==0)seq(c,maxLabels);
    else if(page==1)arrange(c,maxLabels);
    else if(page==2)capture(c,maxLabels);
    else seq(c,false,true);
    if(!maxLabels){
        const char* pageName=page==0?"seq":page==1?"arrange":page==2?"main-capture":"seq-partial";
        auto file=dir+"/"+pageName+"-"+(light?"light":"dark")+"-"+gM.name+".png";
        if(!writeFile(file,encodePng(c,palette(light),kPaletteCount)))throw std::runtime_error("write");
    }
}
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    try{
        for(int m=0;m<3;++m)for(bool light:{false,true})for(int p=0;p<3;++p){
            draw(argv[1],m,light,p,false);
            draw(argv[1],m,light,p,true);
        }
        for(int m=0;m<3;++m)for(bool light:{false,true})draw(argv[1],m,light,3,false);
        std::cout<<"PASS: "<<labelCount<<" padded labels, "<<ellipses<<" deliberate ellipses; normal and max-number states plus partial-region tests, 24 renders\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
