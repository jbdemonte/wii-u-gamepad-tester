#include "test_view.hpp"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace testpad {
namespace {
// Palette shared with src/display.cpp: marine background, mint keys, gold
// values. Reproduced here so the diagnostics match the live card exactly.
constexpr unsigned night=0x000501, shell=0x06200f, edge=0x54a06e, paper=0xd6ffe0,
                   ice=0x86d9a0, hot=0x00ff41, gold=0xffc93c;

void setColor(SDL_Renderer* r,unsigned c) {
    SDL_SetRenderDrawColor(r,c>>16,(c>>8)&255,c&255,255);
}
void dot(SDL_Renderer*,int x,int y,int radius,unsigned c) {
    canvas.rect(x-radius,y-radius,radius*2,radius*2,0,c);
}
void ring(SDL_Renderer*,int x,int y,int radius,unsigned c) {
    canvas.arc({float(x),float(y)},radius,radius,2,c);
}
// A fixed word through the translator: never a literal in the rendering.
const char* W(Display& d,Word id) {
    const char* t=word(id,d.language);
    return t?t:"";
}
int measureDisplay(void* context,int size,const char* text) {
    return static_cast<Display*>(context)->measureText(size,text);
}
// A changing ASCII number: dynamic keeps the glyph cache bounded.
void plainNumber(Display& d,int x,int y,long value,unsigned c) {
    char buf[32];
    std::snprintf(buf,sizeof buf,"%ld",value);
    d.text(x,y,buf,c,true,true);
}
// Menu cell centre, index row*2+col as in session.hpp.
void cellCentre(int index,int& cx,int& cy) {
    cx=diag::menuX+diag::menuStepX*(index%diag::menuCols)+diag::menuW/2;
    cy=diag::menuY+diag::menuStepY*(index/diag::menuCols)+diag::menuH/2;
}
Word menuWord(int index) {
    static const Word words[diag::menuCols*diag::menuRows]={
        Word::MenuButtons,Word::MenuSticks,Word::MenuMotion,Word::MenuInfrared,
        Word::MenuLcdIntro,Word::MenuTouch,Word::MenuRumble,Word::MenuSpeaker,
        Word::MenuPorts,Word::MenuLive};
    return words[index];
}
void caption(Display& d,int x,int y,Word id,int width,unsigned color,
             int baseSize=normalFontSize) {
    const FittedText fit=fitText(d.tr(id),shortWord(id,d.language),word(id,Language::English),
        baseSize,width,&measureDisplay,&d);
#ifdef PREVIEW
    if(!fit.fits && ++d.overlaps<=12) std::fprintf(stderr,"%s %d caption %s > %d\n",d.scenario,int(d.language),fit.text,width);
#endif
    d.renderText(x,y,fit.text,fit.size,color);
}
void header(Display& d,SDL_Renderer*,const Monitor& m,const diag::Session& s,
            const Hardware& hw,Word title) {
    const char* icons[]={"live","buttons","buttons","stick","lcd","lcd","touch","touch","tilt","pointer","rumble","speaker","gamecube","link"};
    const char* icon=icons[int(s.page)];
    if(s.page==diag::Page::Motion) {
        if(!s.source || s.motionTab==diag::MotionTab::MotionPlus) icon="gyro";
        else if(s.motionTab==diag::MotionTab::Point) icon="pointer";
    }
    d.icon(icon,42,38,26,hot);
    int size=24;
    auto t=d.tr(title);
    while(size>13 && d.measureText(size,t)>405) --size;
    int width=d.measureText(size,t);
    d.renderText(64+width/2,38,t,size,paper);
    if(s.now%1000<500) canvas.rect(71+width,28,10,20,0,hot);
    int src=s.source;
    if(src<0) return;
    if(src>=5) {
        char buf[32];
        std::snprintf(buf,sizeof buf,"GameCube %d",src-4);
        d.icon("gamecube",814-d.measureText(16,buf),38,22,ice);
        d.fit(705,38,250,buf,16,ice,1);
        return;
    }
    const auto kind=m.pads[src].kind;
    char buf[80]="GamePad";
    if(src) std::snprintf(buf,sizeof buf,"%s %d%s%s",kind==Kind::Pro?"Pro":hw.pad(src).integrated==1?"Wiimote Plus":"Wiimote",src,
        kind==Kind::Classic || kind==Kind::Nunchuk?" + ":"",
        kind==Kind::Classic?d.tr(Word::KindClassic):kind==Kind::Nunchuk?"Nunchuk":"");
    int deviceSize=15;
    while(deviceSize>13 && d.measureText(deviceSize,buf)>254) --deviceSize;
    int deviceX=760-d.measureText(deviceSize,buf);
    if(kind==Kind::Nunchuk) {
        d.icon("nunchuk",deviceX,38,22,ice);
        deviceX-=23;
    }
    d.icon(!src?"pad":kind==Kind::Pro?"pro":"wiimote",deviceX,38,22,ice);
    d.fit(649,38,254,buf,deviceSize,ice,1);
    d.power(786,38,hw,src);
}
void footer(Display& d,SDL_Renderer*,Word action,bool hasAction) {
    d.action(0,Word::Back,"B");
    if(hasAction) d.action(2,action,"A");
}
Sample controller(const Monitor& m,const diag::Session& s) {
    if(s.source<5) return m.pads[s.source];
    Sample p;
    auto& port=s.ports[s.source-5];
    p.buttons=port.buttons;
    auto axis=[&](int i){return (port.analog[i]-128)/128.f;};
    p.left={axis(0),axis(1)}; p.right={axis(2),axis(3)};
    return p;
}
}
static void drawMenu(TestView&,Display& d,const Monitor& m,const diag::Session& s,const Hardware& hw) {
    header(d,d.renderer,m,s,hw,Word::Tests);
    auto p=controller(m,s);
    bool remote=diag::wiimoteMenuFamily(p.kind);
    d.panel(24,72,226,232);
    d.clip(24,72,226,232);
    if(remote) d.hands(p,s.source,s,{137,186,92},.50);
    else d.body(p,s.source,137,186,p.kind==Kind::GamePad?.36f:.48f);
    d.clip();
    unsigned mask=s.availableMask(m),done=s.done[s.source]&mask;
    d.panel(24,316,226,88);
    caption(d,137,335,Word::TestsDone,208,ice,15);
    char progress[20];
    int count=__builtin_popcount(done),total=__builtin_popcount(mask);
    std::snprintf(progress,sizeof progress,"%d / %d",count,total);
    d.text(137,362,progress,paper,false,true);
    canvas.rect(42,383,190,6,3,ui::line);
    if(count) canvas.rect(42,383,190.f*count/total,6,3,hot);
    const char* icons[]={"buttons","stick","tilt","pointer",remote?"link":"lcd",remote?"gyro":"touch","rumble","speaker","gamecube","live"};
    for(int i=0;i<10;i++) {
        int x,y;
        cellCentre(i,x,y);
        bool enabled=s.menuCellAvailable(i,m),selected=i==s.focus;
        d.panel(x-139,y-30,278,60,selected,enabled && i<8?ui::card:0x000401,enabled && d.pressed(x-139,y-30,278,60));
        unsigned color=selected?hot:enabled?paper:ui::dim;
        d.icon(icons[i],x-112,y,24,color);
        auto id=remote?diag::wiimoteMenuDestination(i).word:menuWord(i);
        d.fit(x+4,y,184,d.tr(id),17,color,-1);
        if(enabled) d.icon(done&(1<<i)?"check":"chev",x+115,y,20,done&(1<<i)?hot:ice);
    }
    d.action(0,Word::Back,"B");
    if(s.source<5) d.action(1,Word::Colour,remote && p.kind!=Kind::Classic?"1":"X",true,true);
    caption(d,506,440,Word::Choose,194,ice,14);
    d.action(2,Word::Open,"A");
}

static void drawButtons(TestView&,Display& d,const Monitor& m,const diag::Session& s,const Hardware& hw) {
    header(d,d.renderer,m,s,hw,Word::MenuButtons);
    d.panel(24,72,806,332);
    auto p=controller(m,s);
    bool gc=s.source>=5;
    if(diag::wiimoteMenuFamily(p.kind)) {
        bool cls=p.kind==Kind::Classic,nun=p.kind==Kind::Nunchuk;
        Scene scene=cls?Scene{120,232,150}:Scene{427,244,196};
        scene.eye=40;
        scene.view=diag::camera(90);
        scene.black=d.wiiBlack;
        auto flat=diag::wiimoteFlatRotation();
        scene.draw(canvas,Kind::Remote,flat,{cls?0.f:.42f,0,0},p,s.source,false,false,&s.buttons);
        auto pill=[&](int x,int y,int w,Button id,const char* label,bool accessory) {
            bool held=(accessory?p.extra:p.buttons)&id;
            bool done=(accessory?s.extra:s.buttons).countOf(id);
            canvas.rect(x,y,w,30,15,done?gold:held?hot:ui::line);
            float inset=done?2.4f:1;
            canvas.rect(x+inset,y+inset,w-2*inset,30-2*inset,15-inset,held?hot:ui::tint);
            d.renderText(x+w/2,y+15,label,15,held?ui::ink:paper);
        };
        if(cls) {
            d.body(p,s.source,440,246,.9,&s.extra);
            d.renderText(120,98,"Wiimote",16,ice);
            d.renderText(440,98,d.tr(Word::KindClassic),16,ice);
            pill(86,333,68,B,"B",false);
        }
        else {
            d.panel(52,104,144,90);
            d.renderText(124,125,"Wiimote",16,ice);
            pill(89,147,70,B,"B",false);
        }
        if(nun) {
            scene.draw(canvas,Kind::Nunchuk,flat,{-.62,.1,0},p,s.source,false,false,&s.extra);
            for(int i=0;i<2;i++) {
                auto id=i?Z:C;
                int x=65+68*i;
                pill(x,217,54,id,i?"Z":"C",true);
            }
            d.renderText(80,281,"Stick",14,ice);
            d.number(180,281,p.left.x); d.number(180,300,p.left.y);
            auto acc=hw.pad(s.source);
            d.renderText(84,332,"ACC (g)",14,ice);
            int y=332;
            for(float v:{acc.nunchukAcc.x,acc.nunchukAcc.y,acc.nunchukAcc.z}) {
                d.number(180,y,acc.nunchukAccValid?v:NAN);
                y+=20;
            }
        }
    } else d.body(p,s.source,366,238,.9,&s.buttons);
    int total=s.expectedButtons(m),done=s.buttonCount();
    d.panel(690,100,128,268);
    caption(d,754,130,Word::MenuButtons,112,ice,16);
    char count[24];
    std::snprintf(count,sizeof count,"%d / %d",done,total);
    d.text(754,169,count,done==total?hot:paper,false,true);
    canvas.rect(703,196,102,5,2,ui::line);
    if(done) canvas.rect(703,196,102.f*done/total,5,2,hot);
    canvas.ellipse({754,236},8,8,hot);
    caption(d,754,260,Word::Pressed,115,paper,14);
    canvas.arc({754,303},9,9,2.4,gold);
    caption(d,754,330,Word::Tested,115,paper,14);
    d.action(0,Word::Back);
    d.action(2,Word::Reset);
    caption(d,406,428,Word::ButtonsCycle,385,ice,14);
    caption(d,406,449,gc?Word::ExitStart:Word::ExitPair,385,gold,13);
    if(s.progress) canvas.rect(242,456,s.progress*.33f,4,2,gold);
}
static void drawSticks(TestView&,Display& d,const Monitor& m,const diag::Session& s,const Hardware& hw) {
    bool gc=s.source>=5,single=!gc && m.pads[s.source].kind==Kind::Nunchuk;
    header(d,d.renderer,m,s,hw,single?Word::SingleStick:Word::MenuSticks);
    const auto phase=s.left.phase();
    float a,b;
    bool ok=s.left.restAverage(a,b) && (single || s.right.restAverage(a,b));
    auto message=phase==diag::RestPhase::Done?(ok?Word::SticksDone:Word::Interrupted):
        phase==diag::RestPhase::Measuring?Word::SticksHold:single?Word::ReleaseStick:Word::Release;
    bool timing=phase==diag::RestPhase::Release || phase==diag::RestPhase::Measuring;
    if(single) {
        const auto& st=s.left;
        d.panel(24,72,806,332);
        canvas.arc({230,238},128,128,2,ui::line);
        canvas.arc({230,238},64,64,1,ui::line);
        canvas.rect(102,238,256,1,0,ui::line);
        canvas.rect(230,110,1,256,0,ui::line);
        auto point=[](Stick pos) {
            auto q=cursor(pos,126);
            return XY{230.f+q.x,238.f+q.y};
        };
        static std::vector<Stick> trace;
        st.tracePoints(s.now,trace);
        for(size_t j=1;j<trace.size();j++)
            canvas.line(point(trace[j-1]),point(trace[j]),2.6f,0x00ad34);
        auto q=point(st.position);
        canvas.ellipse(q,12,12,paper);
        canvas.ellipse(q,10,10,hot);
        d.fit(510,106,140,d.tr(Word::Readings),15,ice,-1);
        d.renderText(671,106,"Min",15,ice);
        d.renderText(771,106,"Max",15,ice);
        float lo,hi,bottom,top;
        if(st.extremes(lo,hi,bottom,top)) {
            for(int i=0;i<2;i++) {
                int y=139+34*i;
                d.renderText(447,y,i?"Y":"X",18,ice);
                d.number(575,y,i?st.position.y:st.position.x);
                d.number(693,y,i?bottom:lo,"%+.3f",ice);
                d.number(793,y,i?top:hi,"%+.3f",ice);
            }
            d.number(793,222,st.maxRadius(),"%.3f");
        }
        canvas.rect(440,199,353,2,0,ui::line);
        d.fit(560,222,240,d.tr(Word::Reach),17,ice,-1);
        d.fit(560,254,240,d.tr(Word::RestOffset),17,ice,-1);
        d.number(793,254,ok?st.restRadius():NAN,"%.3f",hot);
        d.panel(440,281,353,100,false,ui::tint);
        caption(d,616,302,message,335,paper,16);
        if(timing) {
            float left=st.remaining(s.now);
            float duration=phase==diag::RestPhase::Release?diag::releaseMs:diag::measureMs;
            d.number(640,331,left/1000,"%.1f s");
            canvas.rect(458,357,317,7,3,ui::line);
            canvas.rect(458,357,317*(1-left/duration),7,3,hot);
        } else {
            d.fit(616,331,323,d.tr(Word::RestAverage),15,ice);
            d.number(590,357,ok?a:NAN,"X %+.3f");
            d.number(727,357,ok?b:NAN,"Y %+.3f");
        }
        footer(d,d.renderer,Word::ActionStart,true);
        d.action(1,Word::Reset,"1");
        return;
    }
    for(int i=0;i<2;i++) {
        const auto& st=i?s.right:s.left;
        int x=i?632:222;
        d.panel(x-198,72,396,284);
        d.renderText(x-170,96,i?(gc?"C":"R"):"L",17,ice);
        canvas.arc({float(x-100),166},72,72,2,ui::line);
        canvas.rect(x-171,166,142,1,0,ui::line);
        canvas.rect(x-100,95,1,142,0,ui::line);
        float lo,hi,bottom,top;
        if(!st.extremes(lo,hi,bottom,top)) continue;
        auto mark=[&](Stick pos,bool active) {
            if(gc) { pos.x/=128; pos.y/=128; }
            auto q=cursor(pos,70);
            if(active) canvas.ellipse({float(x-100+q.x),float(166+q.y)},6,6,hot);
            else canvas.rect(x-101+q.x,165+q.y,3,3,0,ice);
        };
        static std::vector<Stick> trace;
        st.tracePoints(s.now,trace);
        for(auto point:trace) mark(point,false);
        mark(st.position,true);
        auto pair=[&](int y,const char* name,float a,float b) {
            d.renderText(x+10,y,name,13,ice);
            d.number(x+102,y,a,gc?"%.0f":"%+.3f");
            d.number(x+178,y,b,gc?"%.0f":"%+.3f");
        };
        float offset=gc?128:0;
        d.renderText(x+70,94,"X",15,ice);
        d.renderText(x+148,94,"Y",15,ice);
        pair(120,"XY",st.position.x+offset,st.position.y+offset);
        pair(147,"MIN",lo+offset,bottom+offset);
        pair(174,"MAX",hi+offset,top+offset);
        d.fit(x+67,208,135,d.tr(Word::Reach),14,ice,-1);
        d.number(x+178,208,st.maxRadius(),gc?"%.1f":"%.3f");
        float a,b;
        if((i?s.r:s.l).range(a,b)) {
            float value=gc?s.ports[s.source-5].analog[4+i]:i?m.pads[s.source].r:m.pads[s.source].l;
            d.fit(x-110,260,140,d.tr(Word::Trigger),14,ice,-1);
            char buf[64];
            std::snprintf(buf,sizeof buf,gc?"%.0f [%.0f, %.0f]":"%.3f [%.3f, %.3f]",value,a,b);
            d.text(x+66,260,buf,paper,true,true);
        }
        bool ok=st.restAverage(a,b);
        d.fit(x-80,294,200,d.tr(Word::RestAverage),14,ice,-1);
        d.fit(x-80,327,200,d.tr(Word::RestOffset),14,ice,-1);
        d.number(x+95,294,ok?a+offset:NAN,gc?"%.1f":"%+.3f");
        d.number(x+178,294,ok?b+offset:NAN,gc?"%.1f":"%+.3f");
        d.number(x+178,327,ok?st.restRadius():NAN,"%.3f",gold);
    }
    d.panel(24,364,806,40);
    caption(d,395,384,message,660,gold,16);
    if(timing)
        d.number(798,384,s.left.remaining(s.now)/1000.f,"%.1f s");
    footer(d,d.renderer,Word::ActionStart,true);
    d.action(1,Word::Reset,"X");
}

void TestView::observe(const diag::Session& s,const Hardware& hw) {
    bool pad=s.source==0;
    auto gp=hw.gamePad();
    auto ch=pad?PadMeasurements{}:hw.pad(s.source);
    bool valid=pad?gp.valid:ch.valid;
    uint64_t stamp=pad?gp.timestampMs:ch.timestampMs;
    auto acc=pad?gp.acc:ch.acc;
    if(lastSource!=s.source || lastTab!=int(s.motionTab)) {
        samples=head=lastSample=0;
        lastSource=s.source;
        lastTab=int(s.motionTab);
    }
    if(valid && stamp!=lastSample) {
        history[0][head]=acc;
        history[1][head]=ch.nunchukAccValid?ch.nunchukAcc:Vec3f{NAN,NAN,NAN};
        head=(head+1)%96;
        samples=std::min(samples+1,96);
        lastSample=stamp;
    }
}
void TestView::motion(Display& d,const Monitor& m,const diag::Session& s,const Hardware& hw) {
    using namespace diag;
    bool pad=s.source==0,gyro=pad || s.motionTab==MotionTab::MotionPlus;
    bool point=!pad && s.motionTab==MotionTab::Point;
    header(d,d.renderer,m,s,hw,s.details?Word::Details:Word::MenuMotion);
    auto& p=m.pads[s.source];
    auto& g=s.gyro;
    auto& a=s.remotePose;
    auto& t=s.tilt;
    auto gp=hw.gamePad();
    auto ch=pad?PadMeasurements{}:hw.pad(s.source);
    auto status=pad?SensorTestStatus{}:point?hw.infrared(s.source):hw.motionPlus(s.source);
    bool blocked=!pad && hw.sensorUnavailable(s.source);
    bool wait=!pad && (hw.sensorRestoring(s.source) || status.phase==SensorPhase::Requested);
    bool failed=status.phase==SensorPhase::Failed;
    bool valid=pad?gp.valid:ch.valid;
    auto acc=pad?gp.acc:ch.acc;
    observe(s,hw);
    if(!pad) {
        d.panel(24,72,806,40);
        Word ids[]={Word::Tilt,Word::Point,Word::MenuGyroscope};
        for(int i=0;i<3;i++) {
            bool on=i==int(s.motionTab);
            if(on || d.pressed(tabX0[i],72,266,40)) d.panel(tabX0[i],76,266,32,on,ui::card,d.pressed(tabX0[i],72,266,40));
            caption(d,tabX0[i]+133,92,ids[i],246,on?hot:ice,17);
        }
    }
    d.action(0,Word::Back,"B");
    if(!point) d.action(1,s.details?Word::Close:Word::Details,pad?"X":"1");
    auto row=[&](int x,int y,const char* label,Vec3f v,bool ok,const char* fmt="%+.3f",int axes=3) {
        d.renderText(x+31,y,label,13,ice);
        for(float n:{v.x,v.y,v.z}) { if(!axes--) break; x+=96; d.number(x+53,y,ok?n:NAN,fmt); }
    };
    if(s.details) {
        int top=pad?72:120;
        d.panel(24,top,396,404-top);
        d.panel(432,top,398,404-top);
        d.renderText(64,386,"FPS",13,ice);
        int right=186;
        for(int i:{0,15,s.viewIndex()}) {
            d.number(right,386,s.fps[i]?s.fps[i]:NAN,"%.1f");
            right+=95;
        }
        int y=top+20;
        row(36,y,"RAW",acc,valid);
        for(int stream=0;stream<(p.kind==Kind::Nunchuk && !gyro?2:1);stream++) {
            if(stream) { y+=124; row(36,y,"NUN",ch.nunchukAcc,ch.nunchukAccValid); }
            for(int j=1;j<samples;j++) {
                auto u=history[stream][(head+96-samples+j-1)%96],v=history[stream][(head+96-samples+j)%96];
                auto curve=[&](float a,float b,unsigned c) {
                    if(!std::isfinite(a)||!std::isfinite(b)) return;
                    float x=405-3.8f*(samples-j),h=y+50;
                    float y1=h-std::clamp(a,-2.f,2.f)*16,y2=h-std::clamp(b,-2.f,2.f)*16;
                    canvas.quadrangle({{x,y1},c},{{x+3.8f,y2},c},{{x+3.8f,y2+1.6f},c},{{x,y1+1.6f},c});
                };
                curve(u.x,v.x,0xff7878); curve(u.y,v.y,hot); curve(u.z,v.z,0x71baff);
            }
            if(!gyro) {
                auto raw=stream?ch.nunchukAcc:acc;
                row(36,y+94,"FRAME",{-raw.x,raw.y,-raw.z},stream?ch.nunchukAccValid:valid);
            }
        }
        if(gyro) {
            auto D=pad?gp.direction:ch.mplusDirection;
            bool ok=valid && (pad || ch.mplusValid);
            for(int i=0;i<3;i++) {
                char name[]={'D',char('1'+i),0};
                row(448,top+24+i*28,name,{D.m[i][0],D.m[i][1],D.m[i][2]},ok);
            }
            Vec3f gravity{-D.m[0][1],-D.m[1][1],-D.m[2][1]};
            row(448,top+116,"g",gravity,ok);
            float n=std::hypot(acc.x,acc.y,acc.z),l=std::hypot(gravity.x,gravity.y,gravity.z);
            float dot=acc.x*gravity.x+acc.y*gravity.y+acc.z*gravity.z;
            d.renderText(510,top+150,"ACC / g",15,ice);
            d.number(785,top+150,ok && n>=.9f && n<=1.1f && l>0?std::acos(std::clamp(dot/(n*l),-1.f,1.f))*57.29578f:NAN,"%.1f");
            row(36,top+139,"GYRO",pad?gp.gyro:ch.mplusVel,ok);
            row(36,top+165,"ANGLE",pad?gp.angle:ch.mplusAngles,ok);
            if(!pad) {
                char codes[72];
                std::snprintf(codes,sizeof codes,"CH %d   EXT %d   REQ %d   SDK %d",s.source,ch.extensionType,status.requestedMode,status.observedMode);
                d.text(630,top+194,codes,paper,true,true);
            }
        } else {
            caption(d,630,145,Word::Level,350,ice);
            canvas.arc({531,231},61,61,2,ui::line);
            if(a.visible()) canvas.ellipse({531+a.filtered.x*56,231-a.filtered.z*56},6,6,hot);
            d.number(782,197,a.visible()?a.magnitude:NAN,"%.3f g");
            d.number(782,228,a.visible()?a.roll:NAN,"R %+.1f");
            d.number(782,259,a.visible()?a.pitch:NAN,"P %+.1f");
            row(450,321,"REF",{t.refRoll,t.refPitch,0},t.reference,"%+.1f",2);
            row(450,350,"DELTA",{t.relativeRoll,t.relativePitch,0},t.reference,"%+.1f",2);
        }
        return;
    }
    if(point) {
        d.panel(24,120,806,284);
        for(int i=0;i<4;i++) {
            float x,y;
            PointerTest::targetCentre(i,x,y);
            canvas.arc({x,y},30,30,3,s.pointer.targets()[i]?hot:gold);
            if(s.pointer.targets()[i]) d.icon("check",x,y,22,hot);
            else plainNumber(d,x,y,i+1,paper);
            if(s.pointer.hovering() && s.pointer.hoverTarget()==i) canvas.arc({x,y},25,25,4,hot,0,6.283f*s.pointer.hoverProgress());
        }
        caption(d,427,380,blocked||failed?Word::ErrorSensor:wait?Word::Wait:s.pointer.complete()?Word::TargetsDone:
                s.pointer.cursorVisible()?Word::AimEach:Word::AimSensor,760,paper);
        if(s.pointer.cursorVisible()) d.icon("pointer",s.pointer.cursorX(),s.pointer.cursorY(),28,hot);
        if(!wait && !blocked && !failed) d.action(2,Word::Restart,"A");
        return;
    }
    if(pad) {
        d.room(24,72,806,332,310);
        caption(d,427,109,g.valid?Word::MovePad:Word::KindNoSignal,440,paper);
        Scene scene{427,270,128,6,Mat3::identity(),d.wiiuBlack};
        scene.scale=scene.fitPad(g.pose);
        scene.draw(canvas,Kind::GamePad,g.pose,{},p,0,false,!g.valid);
        d.action(2,Word::Centre,"A",g.valid);
        for(int i=0;i<2;i++) {
            int x=i?658:36;
            d.panel(x,88,160,154);
            d.renderText(x+80,111,i?(d.asciiSymbols?"Angle (deg)":"Angle (°)"):(d.asciiSymbols?"Gyro (deg/s)":"Gyro (°/s)"),15,ice);
            auto vec=i?gp.angle:gp.gyro;
            int y=146,j=0;
            for(float v:{vec.x,vec.y,vec.z}) {
                char axis[]={char('X'+j),0};
                d.renderText(x+21,y,axis,15,j==0?ui::red:j==1?hot:0x71baff);
                d.number(x+142,y,g.valid?v*360:NAN,i?"%+.0f":"%+.1f");
                j++; y+=34;
            }
        }
        return;
    } else {
        d.room(24,120,806,284,390);
        Word prompt=Word::AimTV;
        float progress=0;
        if(gyro) {
            prompt=blocked?Word::ErrorSensor:wait || g.pending?Word::HoldStill:failed?Word::MotionPlusNotDetected:
                   !g.valid?Word::NoSensorData:Word::AimA;
            if(wait && s.now>=status.startedMs) progress=std::min(1.f,(s.now-status.startedMs)/5000.f);
            if(!blocked && !wait) d.action(2,failed?Word::Retry:Word::Centre,"A",failed || (g.valid && !g.pending));
        } else {
            switch(t.prompt()) {
            case TiltPrompt::TooTilted: prompt=Word::TooTilted; break;
            case TiltPrompt::AccelRange: prompt=Word::AccelRange; break;
            case TiltPrompt::Left: prompt=Word::TiltLeft; break;
            case TiltPrompt::Right: prompt=Word::TiltRight; break;
            case TiltPrompt::Raise: prompt=Word::RaiseTip; break;
            case TiltPrompt::Lower: prompt=Word::LowerTip; break;
            case TiltPrompt::ReturnToCentre: prompt=Word::ReturnStart; break;
            case TiltPrompt::Done: prompt=Word::TiltDone; break;
            default: break;
            }
            if(!a.visible()) prompt=Word::NoSensorData;
            progress=t.reference?t.holdProgressValue:t.refProgressValue;
            d.action(2,Word::Restart,"A",a.visible());
        }
        d.clip(24,120,806,284);
        d.hands(p,s.source,s,{427,291,126},.8,gyro);
        d.clip();
        caption(d,427,155,prompt,370,paper,17);
        if(progress>0) canvas.rect(250,173,354*progress,4,2,hot);
    }
    auto gauges=[&](int x,float roll,float pitch,bool enabled) {
        d.panel(x,132,158,gyro?250:180);
        d.renderText(x+79,156,x>427?"Wiimote":"Nunchuk",16,paper);
        auto gauge=[&](int y,const char* name,float v,float max,float initial,bool ok) {
            d.icon(name,x+24,y,20,ice);
            d.number(x+140,y,ok?v:NAN,d.asciiSymbols?"%+.0f":"%+.0f°");
            canvas.rect(x+15,y+20,128,4,2,ui::line);
            if(ok) canvas.ellipse({x+79+64*v/max,float(y+22)},5,5,hot);
            if(!gyro && t.reference && x>427) canvas.rect(x+78+64*initial/max,y+15,2,14,0,gold);
        };
        gauge(203,"roll",roll,90,t.refRoll,enabled);
        gauge(263,"pitch",pitch,90,t.refPitch,enabled);
        if(gyro) gauge(323,"yaw",g.yaw,180,0,g.valid && g.heading);
    };
    gauges(660,gyro?g.roll:a.roll,gyro?g.pitch:a.pitch,gyro?g.valid:a.visible());
    if(!gyro) {
        if(p.kind==Kind::Nunchuk) {
            gauges(36,s.nunPose.roll,s.nunPose.pitch,s.nunPose.visible());
            d.panel(36,322,158,68);
            for(int i=0;i<2;i++) {
                bool on=p.extra&(i?Z:C);
                canvas.rect(46+i*70,330,62,20,10,on?hot:ui::tint);
                d.renderText(77+i*70,340,i?"Z":"C",13,on?ui::ink:paper);
            }
            d.number(109,369,p.left.x,"%+.2f");
            d.number(183,369,p.left.y,"%+.2f");
        }
        d.panel(660,322,158,68);
        caption(d,739,340,Word::Gestures,143,ice,14);
        for(int i=0;i<4;i++) canvas.ellipse({685.f+36*i,367},7,7,t.acquired[i]?hot:ui::line);
    } else {
        d.panel(36,180,158,198);
        auto axes=[&](int top,const char* title,Vec3f values,const char* format) {
            d.renderText(115,top,title,14,ice);
            int i=0;
            for(float v:{values.x,values.y,values.z}) {
                int y=top+21+19*i;
                char axis[]={char('X'+i++),0};
                d.renderText(56,y,axis,14,ice);
                d.number(180,y,g.valid?v*360:NAN,format);
            }
        };
        axes(195,d.asciiSymbols?"Gyro (deg/s)":"Gyro (°/s)",ch.mplusVel,"%+.1f");
        axes(276,d.asciiSymbols?"Angle (deg)":"Angle (°)",ch.mplusAngles,"%+.0f");
        d.renderText(75,361,d.asciiSymbols?"Delta (deg)":"Delta (°)",13,gold);
        d.number(180,361,g.valid?g.distance:NAN,"%.1f",gold);
    }
}

static void drawLcdIntro(TestView&,Display& d,const Monitor& m,const diag::Session& s,
                         const Hardware& hw) {
    SDL_Renderer* r=d.renderer;
    header(d,r,m,s,hw,Word::MenuLcdIntro);
    d.panel(24,72,806,332);
    d.icon("lcd",427,135,80,hot);
    d.text(427,180,W(d,Word::LcdIntroHelp),paper,false);
    d.text(427,230,W(d,Word::LcdIntroTouch),ice,true);
    d.text(427,262,W(d,Word::LcdIntroA),ice,true);
    footer(d,r,Word::ActionLcd,true);

}

// ---------------------------------------------------------------------------
// Lcd: full screen colour, no text at all.
// ---------------------------------------------------------------------------
static unsigned lcdColour(diag::LcdColor c) {
    switch(c) {
    case diag::LcdColor::Black: return 0x000000;
    case diag::LcdColor::White: return 0xFFFFFF;
    case diag::LcdColor::Red: return 0xFF0000;
    case diag::LcdColor::Green: return 0x00FF00;
    case diag::LcdColor::Blue: return 0x0000FF;
    default: return 0x808080;
    }
}
static void drawTouch(TestView&,Display& d,const Monitor& m,const diag::Session& s,
                      const Hardware& hw) {
    SDL_Renderer* r=d.renderer;
    for(int row=0;row<9;row++) for(int col=0;col<16;col++) {
        int x=(col*854+15)/16, y=(row*480+8)/9;
        box(r,x,y,((col+1)*854+15)/16-x-1,((row+1)*480+8)/9-y-1,
            s.grid.cell(col,row)?hot:shell);
    }
    static std::vector<testpad::Point> trace;
    s.grid.tracePoints(trace);
    for(const testpad::Point& pt:trace) dot(r,pt.x,pt.y,2,ice);
    auto pt=s.grid.point;
    int y=pt.y<90?440:38;
    box(r,82,y-31,690,62,night,10);
    char data[64];
    std::snprintf(data,sizeof data,"%d / 144   X %d   Y %d",s.grid.total(),pt.x,pt.y);
    d.text(427,y-13,data,gold,true,true);
    d.text(427,y+10,W(d,Word::SummaryHold),paper,true);
    if(s.grid.exiting(s.now)) {
        ring(r,pt.x,pt.y,14,gold);
        box(r,177,y+24,500*(diag::stillMs-s.grid.remaining(s.now))/diag::stillMs,4,gold);
    }
    (void)m; (void)hw;

}

// ---------------------------------------------------------------------------
// Summary: the touch result, the cells checked and the reprise zone.
// ---------------------------------------------------------------------------
static void drawSummary(TestView&,Display& d,const Monitor& m,const diag::Session& s,
                        const Hardware& hw) {
    SDL_Renderer* r=d.renderer;
    header(d,r,m,s,hw,Word::SummaryTitle);
    d.panel(24,72,806,332);
    d.icon("touch",427,135,80,hot);
    d.text(427,180,W(d,Word::SummaryCells),ice,true);
    char buf[24];
    std::snprintf(buf,sizeof buf,"%d / %d",s.grid.total(),diag::touchCells);
    d.text(427,230,buf,gold,true,true);
    d.action(1,Word::SummaryResume,"X");
    footer(d,r,Word::ActionRestart,true);

}

// ---------------------------------------------------------------------------
// Rumble / Speaker: effects on demand, with their real hardware state.
// ---------------------------------------------------------------------------
static void drawRumble(bool failed,Display& d,const Monitor& m,const diag::Session& s,
                       const Hardware& hw) {
    SDL_Renderer* r=d.renderer;
    header(d,r,m,s,hw,Word::MenuRumble);
    d.panel(24,72,806,332);
    d.icon("rumble",427,135,80,hot);
    bool can=s.available(diag::Page::Rumble,m);
    d.text(427,239,can?W(d,Word::RumbleHelp):W(d,Word::RumbleNoMotor),
           can?paper:edge,false);
    int src=s.source;
    bool on=false;
    if(src>=0&&src<5) on=hw.vibrationActive(src);
    else if(src>=diag::gcSource0) on=(hw.gameCubeVibrationMask()&(1u<<(src-diag::gcSource0)))!=0;
    caption(d,427,200,on?Word::RumbleOn:failed?Word::ErrorSource:
        s.done[src]&(1<<6)?Word::Done:Word::MenuRumble,740,failed?gold:hot,22);
    if(src>=5) caption(d,427,300,Word::UsbPower,760,ice);

    footer(d,r,Word::ActionPulse,can);

}
static const char* speakerStepName(SpeakerStep step) {
    switch(step) {
    case SpeakerStep::OnRequested: case SpeakerStep::OnConfirmed: return "ON";
    case SpeakerStep::PlayRequested: case SpeakerStep::PlayConfirmed: return "PLAY";
    case SpeakerStep::Streaming: case SpeakerStep::LastPacketWait: return "STREAM";
    case SpeakerStep::OffRequested: case SpeakerStep::OffConfirmed: return "OFF";
    case SpeakerStep::Idle: break;
    }
    return "-";
}
static void drawSpeaker(TestView&,Display& d,const Monitor& m,const diag::Session& s,
                        const Hardware& hw) {
    SDL_Renderer* r=d.renderer;
    header(d,r,m,s,hw,Word::MenuSpeaker);
    d.panel(24,72,806,332);
    d.icon("speaker",427,135,80,hot);
    const bool can=s.available(diag::Page::Speaker,m);
    caption(d,427,238,can?Word::Listen:Word::ErrorSource,780,can?paper:edge);
    if(can) caption(d,427,378,Word::SpeakerVolumeHelp,780,ice,smallFontSize);
    SpeakerStatus sp;
    const bool have=s.source>0&&s.source<5;
    if(have) sp=hw.speaker(s.source);
    const char* state=nullptr;
    unsigned stateColor=gold;
    if(can && have) {
        switch(sp.phase) {
        case SpeakerPhase::Starting: case SpeakerPhase::Stopping:
            state=W(d,Word::Wait); break;
        case SpeakerPhase::Done:
            state=sp.packetsSent>0?W(d,Word::Done):W(d,Word::SpeakerNoPackets);
            stateColor=sp.packetsSent>0?hot:gold; break;
        case SpeakerPhase::Playing:
            state=W(d,Word::SpeakerOn); stateColor=hot; break;
        case SpeakerPhase::Busy:
            state=W(d,Word::SpeakerBusy); break;
        case SpeakerPhase::Failed:
            state=W(d,Word::ErrorSpeaker); break;
        case SpeakerPhase::Idle:
            if(sp.step!=SpeakerStep::Idle)
                state=sp.packetsSent>0?W(d,Word::Done):W(d,Word::SpeakerNoPackets);
            break;
        }
    }
    d.fit(427,202,740,state?state:d.tr(Word::MenuSpeaker),22,state?stateColor:paper);
    const bool attempted=sp.phase!=SpeakerPhase::Idle || sp.step!=SpeakerStep::Idle;
    if(can && have && attempted) {
        if(sp.packetsSent>0) {
            caption(d,300,266,Word::SpeakerPackets,220,ice,smallFontSize);
            plainNumber(d,545,266,sp.packetsSent,paper);
        } else {
            caption(d,427,266,Word::SpeakerNoPackets,420,paper,smallFontSize);
        }
        caption(d,300,298,Word::LabelPhase,220,ice,smallFontSize);
        d.text(545,298,speakerStepName(sp.step),paper,true);
        if(sp.error!=0 || sp.lastCode!=0) {
            caption(d,300,330,Word::LabelRawCodes,220,ice,smallFontSize);
            plainNumber(d,545,330,sp.error!=0?sp.error:sp.lastCode,gold);
        }
    }
    const Word action=have && sp.phase==SpeakerPhase::Failed?Word::Retry:Word::ActionPlay;
    footer(d,r,action,can);
}

static Word connectionStatusWord(diag::ConnectionStatus status) {
    switch(status) {
    case diag::ConnectionStatus::Receiving: return Word::StatusReceiving;
    case diag::ConnectionStatus::Silence: return Word::StatusSilence;
    case diag::ConnectionStatus::Disconnected: return Word::StatusDisconnected;
    case diag::ConnectionStatus::Stopped: return Word::StatusStopped;
    case diag::ConnectionStatus::OtherController: return Word::StatusOtherController;
    }
    return Word::StatusSilence;
}

static Word connectionModeWord(diag::ConnectionMode mode) {
    switch(mode) {
    case diag::ConnectionMode::Observation: return Word::ModeObservation;
    case diag::ConnectionMode::Vibration: return Word::ModeVibration;
    case diag::ConnectionMode::Sound: return Word::ModeSound;
    }
    return Word::ModeObservation;
}

static std::string connectionDuration(uint64_t ms) {
    char buf[40];
    std::snprintf(buf,sizeof buf,"%.1fs",double(ms)/1000.0);
    return buf;
}

static void drawConnection(Display& d,const Monitor& m,const diag::Session& s,
                           const Hardware& hw,const diag::ConnectionController* c) {
    if(!c) return;
    bool summary=c->summaryShown();
    header(d,d.renderer,m,s,hw,Word::MenuConnection);
    if(summary && c->nextChannel()!=c->summaryChannel()) {
        char channels[32];
        std::snprintf(channels,sizeof channels,"CH %d > %d",c->summaryChannel(),c->nextChannel());
        d.renderText(440,38,channels,14,gold);
    }
    char rawLine1[160],rawLine2[160];
    if(!summary) {
        d.panel(24,72,806,40);
        for(int i=0;i<3;i++) {
            bool active=int(c->selectedMode())==i;
            if(active || d.pressed(diag::tabX0[i],72,266,40)) d.panel(diag::tabX0[i],76,266,32,active,ui::card,d.pressed(diag::tabX0[i],72,266,40));
            caption(d,diag::tabX0[i]+133,92,connectionModeWord(diag::ConnectionMode(i)),242,active?hot:ice,16);
        }
        d.panel(24,120,806,72);
        auto status=c->status();
        caption(d,178,143,connectionStatusWord(status),280,status==diag::ConnectionStatus::Receiving?hot:ui::red,18);
        d.number(253,171,c->elapsedMs()/1000.f,"%.1f s");
        d.panel(24,202,396,160);
        d.panel(432,202,398,160);
        d.panel(24,370,806,34);
        auto metric=[&](int y,Word label,const char* value,unsigned color=paper) {
            int x=39;
            if(y==220 || y==240) { x=y==220?350:590; y=156; }
            else y=216+(y-140)/20*18-(y>=260?36:0);
            d.fit(x+79,y,158,d.tr(label),14,ice,-1);
            if(label==Word::LabelPhase) d.fit(x+273,y,184,value,14,color,1);
            else d.text(x+(x==39?365:220)-int(std::strlen(value))*5,y,value,color,true,true);
        };
        char buf[96];
        const auto totals=c->totals();
        if(c->hasLastGood()) {
            std::snprintf(buf,sizeof buf,"%llums",
                static_cast<unsigned long long>(c->timeSinceLastGoodMs()));
            metric(140,Word::LabelLastGood,buf);
        } else metric(140,Word::LabelLastGood,"-",edge);
        std::snprintf(buf,sizeof buf,"%llums",
            static_cast<unsigned long long>(c->longestGapMs()));
        metric(160,Word::LabelLongestGap,buf);
        if(c->hasLastLevel()) {
            std::snprintf(buf,sizeof buf,"%d/4 %llums",c->lastLevel(),
                static_cast<unsigned long long>(c->levelAgeMs()));
            metric(180,Word::LabelBatteryAge,buf);
        } else metric(180,Word::LabelBatteryAge,"-",edge);
        std::snprintf(buf,sizeof buf,"%llu",static_cast<unsigned long long>(totals.gaps));
        metric(200,Word::LabelInterruptions,buf);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.disconnects));
        metric(220,Word::LabelDisconnects,buf);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.reconnects));
        metric(240,Word::LabelReconnects,buf);
        std::snprintf(buf,sizeof buf,"K%llu W%llu P%llu",
            static_cast<unsigned long long>(totals.kpadErrors),
            static_cast<unsigned long long>(totals.wpadErrors),
            static_cast<unsigned long long>(totals.probeErrors));
        metric(260,Word::LabelErrors,buf);
        std::snprintf(buf,sizeof buf,"%llu",static_cast<unsigned long long>(totals.waits));
        metric(280,Word::LabelWaits,buf);
        metric(300,Word::LabelPhase,d.tr(connectionModeWord(c->activePhase())),c->effectPhaseActive()?gold:paper);
        if(totals.hasLastEffect) {
            std::snprintf(buf,sizeof buf,"%.1fs  %s",
                double(totals.lastEffectTimeMs)/1000.0,
                totals.lastEffect==diag::EffectKind::Sound?"S":"V");
            metric(320,Word::LabelLastEffect,buf);
        } else metric(320,Word::LabelLastEffect,"-",edge);

        const auto& rec=c->lastFrame();
        char fields[8][12];
        int next=0;
        auto opt=[&](bool present,int value) -> const char* {
            if(!present) return "-";
            auto slot=fields[next++];
            std::snprintf(slot,12,"%d",value);
            return slot;
        };
        std::snprintf(rawLine1,sizeof rawLine1,"CH%d EXT%s BAT%s:%s S%s K%s W%s",
            c->summaryChannel(),opt(rec.hasExtension,rec.extension),opt(rec.hasBatteryRaw,rec.batteryRaw),
            rec.hasBatteryRaw?(rec.batteryValid?"1":"0"):"-",opt(rec.hasSamples,rec.samples),
            opt(rec.hasKpadError,rec.kpadError),opt(rec.hasWpadError,rec.wpadError));
        std::snprintf(rawLine2,sizeof rawLine2,"PR%s FR%s RD%s DUR%llu EV%llu",
            opt(c->currentProbeKnown(),c->currentProbeRaw()),opt(rec.hasFrameGap,rec.frameGapMs),
            opt(rec.hasReadGap,rec.readGapMs),static_cast<unsigned long long>(c->elapsedMs()),
            static_cast<unsigned long long>(c->evictedEvents()));
    } else {
        d.panel(24,72,806,332);
        caption(d,427,99,Word::ActionSummary,400,hot,26);
        caption(d,120,134,Word::LabelSummaryChannel,170,ice,smallFontSize);
        char buf[64];
        std::snprintf(buf,sizeof buf,"%d",c->summaryChannel());
        d.text(218,134,buf,hot,true,true);
        caption(d,450,134,Word::LabelNextChannel,170,ice,smallFontSize);
        std::snprintf(buf,sizeof buf,"%d",c->nextChannel());
        d.text(548,134,buf,gold,true,true);
        const int colPhase=100,colDur=207,colGap=300,colDisc=412,
                  colRecon=526,colErr=636,colWait=746;
        caption(d,colPhase,158,Word::LabelPhase,130,ice,smallFontSize);
        caption(d,colDur,158,Word::LabelDuration,96,ice,smallFontSize);
        caption(d,colGap,158,Word::LabelInterruptions,104,ice,smallFontSize);
        caption(d,colDisc,158,Word::LabelDisconnects,104,ice,smallFontSize);
        caption(d,colRecon,158,Word::LabelReconnects,100,ice,smallFontSize);
        caption(d,colErr,158,Word::LabelErrors,92,ice,smallFontSize);
        caption(d,colWait,158,Word::LabelWaits,92,ice,smallFontSize);
        const diag::ConnectionMode modes[3]={
            diag::ConnectionMode::Observation,diag::ConnectionMode::Vibration,
            diag::ConnectionMode::Sound};
        for(int i=0;i<3;i++) {
            const int y=182+i*22;
            const auto& t=c->phaseTotals(modes[i]);
            caption(d,colPhase,y,connectionModeWord(modes[i]),130,paper,smallFontSize);
            d.text(colDur,y,connectionDuration(t.monitoredMs).c_str(),paper,true,true);
            std::snprintf(buf,sizeof buf,"%llu",static_cast<unsigned long long>(t.gaps));
            d.text(colGap,y,buf,paper,true,true);
            std::snprintf(buf,sizeof buf,"%llu",
                static_cast<unsigned long long>(t.disconnects));
            d.text(colDisc,y,buf,paper,true,true);
            std::snprintf(buf,sizeof buf,"%llu",
                static_cast<unsigned long long>(t.reconnects));
            d.text(colRecon,y,buf,paper,true,true);
            std::snprintf(buf,sizeof buf,"%llu",
                static_cast<unsigned long long>(t.kpadErrors+t.wpadErrors+t.probeErrors));
            d.text(colErr,y,buf,paper,true,true);
            std::snprintf(buf,sizeof buf,"%llu",
                static_cast<unsigned long long>(t.waits));
            d.text(colWait,y,buf,paper,true,true);
        }
        const auto totals=c->totals();
        auto pair=[&](int y,int labelX,int valueX,Word label,const char* value,
                      unsigned color=paper) {
            caption(d,labelX,y,label,150,ice,smallFontSize);
            d.text(valueX,y,value,color,true,true);
        };
        pair(254,112,230,Word::LabelDuration,connectionDuration(totals.monitoredMs).c_str());
        if(totals.hasLastEffect) {
            std::snprintf(buf,sizeof buf,"%.1fs  %s",
                double(totals.lastEffectTimeMs)/1000.0,
                totals.lastEffect==diag::EffectKind::Sound?"S":"V");
            pair(254,490,660,Word::LabelLastEffect,buf);
        } else pair(254,490,660,Word::LabelLastEffect,"-",edge);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.gaps));
        pair(276,112,230,Word::LabelInterruptions,buf);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.kpadErrors+totals.wpadErrors+totals.probeErrors));
        pair(276,490,660,Word::LabelErrors,buf);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.disconnects));
        pair(298,112,230,Word::LabelDisconnects,buf);
        std::snprintf(buf,sizeof buf,"%llu",
            static_cast<unsigned long long>(totals.reconnects));
        pair(298,490,660,Word::LabelReconnects,buf);
        std::snprintf(buf,sizeof buf,"%llums",
            static_cast<unsigned long long>(c->longestGapMs()));
        pair(320,112,230,Word::LabelLongestGap,buf);
        if(c->hasLastLevel()) {
            std::snprintf(buf,sizeof buf,"%d/4 %llums",c->lastLevel(),
                static_cast<unsigned long long>(c->levelAgeMs()));
            pair(320,490,660,Word::LabelBatteryAge,buf);
        } else pair(320,490,660,Word::LabelBatteryAge,"-",edge);
        std::snprintf(buf,sizeof buf,"CSV  %llu / %d    EV- %llu",
            static_cast<unsigned long long>(c->eventCount()),diag::connectionEventCapacity,
            static_cast<unsigned long long>(c->evictedEvents()));
        d.text(427,340,buf,ice,true,true);
    }

    if(!summary) {
        caption(d,630,216,Word::LabelRecentEvents,375,ice,14);
        d.text(42+5*int(std::strlen(rawLine1)),378,rawLine1,ice,true,true);
        d.text(42+5*int(std::strlen(rawLine2)),394,rawLine2,ice,true,true);
        const int count=c->eventCount();
        int y=236;
        for(int i=std::max(0,count-7);i<count;i++,y+=19) {
            const auto ev=c->eventAt(i);
            const auto& rec=ev.record;
            using E=diag::ConnectionEventType;
            using R=diag::ConnectionResult;
            Word label=Word::LabelPhase;
            unsigned color=paper;
            std::string extra;
            switch(ev.type) {
            case E::Absence: case E::Loss: label=Word::StatusSilence; color=gold; break;
            case E::SilenceStart: label=Word::StatusSilence; color=gold; break;
            case E::SilenceEnd: case E::Reconnect:
                label=ev.type==E::Reconnect?Word::LabelReconnects:Word::StatusReceiving;
                color=hot; extra=connectionDuration(rec.durationMs); break;
            case E::Disconnect: label=Word::StatusDisconnected; color=0xffa0a0; break;
            case E::OtherController: label=Word::StatusOtherController; color=gold; break;
            case E::Error:
                label=rec.result==R::Recover?Word::StatusReceiving:Word::LabelErrors;
                color=rec.result==R::Recover?ice:gold;
                if(rec.hasKpadError && rec.kpadError) extra="K "+std::to_string(rec.kpadError);
                else if(rec.hasWpadError && rec.wpadError) extra="W "+std::to_string(rec.wpadError);
                else if(rec.hasProbeError) extra="P "+std::to_string(rec.probeError);
                break;
            case E::ExtensionChange: label=Word::LabelRawCodes; extra="EXT "+std::to_string(rec.extension); break;
            case E::Battery: label=Word::Battery; extra=std::to_string(rec.lastLevel)+"/4"; break;
            case E::LoopGap: label=Word::LabelInterruptions; extra=connectionDuration(rec.durationMs); break;
            case E::PhaseStart: label=Word::ActionStartPhase; break;
            case E::PhaseStop: label=Word::StatusStopped; break;
            case E::StartRefused: label=Word::Wait; color=gold; break;
            case E::Effect:
                label=connectionModeWord(rec.phase);
                if(rec.result==R::Requested) extra="...";
                if(rec.result==R::Accepted) extra="OK";
                if(rec.result==R::Done) extra="END";
                if(rec.result==R::Stopped) extra="STOP";
                if(rec.result==R::Failed) { color=gold; extra="ERR"; }
                break;
            default: label=Word::StatusStopped; break;
            }
            d.text(490,y,connectionDuration(rec.timeMs).c_str(),ice,true,true);
            caption(d,634,y,label,176,color,smallFontSize);
            d.text(772,y,extra.c_str(),color,true,true);
        }
    } else {
        if(c->confirmPending() || c->noticeNeedWiimote()) {
            caption(d,427,377,c->confirmPending()?Word::ConnectionConfirmPrompt:Word::LabelNeedWiimote,800,gold,smallFontSize);
        } else if(c->exportSucceeded() || !c->exportError().empty()) {
            bool ok=c->exportSucceeded();
            auto& detail=ok?c->exportPath():c->exportError();
            auto prefix=d.tr(ok?Word::LabelExported:Word::LabelExportFailed);
            auto& line=d.exportLine;
            if(d.exportDetail!=detail || d.exportPrefix!=prefix) {
                d.exportDetail=detail;
                d.exportPrefix=prefix;
                line=d.exportPrefix+"  "+detail;
                for(size_t n=detail.size()/2;n>5 && d.measureText(13,line.c_str())>770;--n)
                    line=d.exportPrefix+"  "+detail.substr(0,n)+"..."+detail.substr(detail.size()-n);
            }
            d.fit(427,377,800,line.c_str(),smallFontSize,ok?hot:gold);
        }
    }

    d.action(0,Word::Back,"B");
    if(!summary) {
        d.action(1,Word::ActionSummary,"1");
        if(c->selectedMode()==diag::ConnectionMode::Observation) {
            caption(d,616,440,Word::SleepHint,406,gold,14);
        } else d.action(2,c->effectPhaseActive()?Word::ActionStopPhase:Word::ActionStartPhase,"A");
    } else if(c->confirmPending()) {
        d.action(1,Word::ActionCancel);
        d.action(2,Word::ActionConfirm,"A");
    } else {
        d.action(1,c->exportSucceeded()?Word::LabelExported:Word::ActionExport,"2",!c->exportSucceeded());
        d.action(2,Word::ActionNewSession,"A");
    }
}
static void drawPorts(TestView&,Display& d,const Monitor& m,const diag::Session& s,const Hardware& hw) {
    header(d,d.renderer,m,s,hw,Word::MenuPorts);
    for(int i=0;i<4;i++) {
        int x=diag::portX+i%2*diag::portStepX,y=diag::portY+i/2*diag::portStepY;
        auto& g=s.ports[i];
        d.panel(x,y,397,98,s.focus==i,ui::card,d.pressed(x,y,397,98));
        d.icon("gamecube",x+37,y+49,38,g.present?hot:ice);
        plainNumber(d,x+82,y+49,i+1,paper);
        caption(d,x+240,y+49,!g.present?Word::PortEmpty:g.wavebird?Word::PortWaveBird:
            !g.motor?Word::PortNoMotor:Word::PortWired,263,s.focus==i?hot:paper);
    }
    d.panel(24,292,806,112);
    Word names[]={Word::AdapterAbsent,Word::AdapterReady,Word::Busy,Word::Inaccessible,Word::ErrorGc};
    caption(d,427,320,names[s.adapterStatus],740,s.adapterStatus==1?hot:gold);
    caption(d,427,368,Word::UsbPower,740,ice,15);
    caption(d,406,440,Word::Choose,378,ice,15);
    d.action(0,Word::Back,"B");
    d.action(2,Word::Open,"A",s.ports[s.focus].present);
}

void TestView::draw(Display& d,const Monitor& m,const diag::Session& s,
                    const Hardware& hw,diag::Action lastAction,bool success,
                    const diag::ConnectionController* connection) {
    if(!d.renderer) return;
    d.begin(s);
    if(s.page!=diag::Page::Motion) {
        samples=head=0; lastSample=0; lastSource=-1; lastTab=-1;
    }
    if(s.page!=diag::Page::Rumble) pulseFailed=false;
    if(lastAction==diag::Action::Pulse) pulseFailed=!success;
    switch(s.page) {
    case diag::Page::Live: break; // Never called on the live card.
    case diag::Page::Menu: drawMenu(*this,d,m,s,hw); break;
    case diag::Page::Buttons: drawButtons(*this,d,m,s,hw); break;
    case diag::Page::Sticks: drawSticks(*this,d,m,s,hw); break;
    case diag::Page::Motion:
        motion(d,m,s,hw);
        break;
    case diag::Page::Infrared: break; // Menu alias for Motion / Point.
    case diag::Page::LcdIntro: drawLcdIntro(*this,d,m,s,hw); break;
    case diag::Page::Lcd: setColor(d.renderer,lcdColour(s.lcd.color)); SDL_RenderClear(d.renderer);  break;
    case diag::Page::Touch: drawTouch(*this,d,m,s,hw); break;
    case diag::Page::Summary: drawSummary(*this,d,m,s,hw); break;
    case diag::Page::Rumble: drawRumble(pulseFailed,d,m,s,hw); break;
    case diag::Page::Speaker: drawSpeaker(*this,d,m,s,hw); break;
    case diag::Page::Ports: drawPorts(*this,d,m,s,hw); break;
    case diag::Page::Connection: drawConnection(d,m,s,hw,connection); break;
    }
}
}
