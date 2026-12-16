#include "model.hpp"
#include <algorithm>
#include <cmath>
#ifdef CHECK_WUT
#include <padscore/kpad.h>
#include <vpad/input.h>
#define SDK(symbol, value) static_assert(symbol == value)
#else
#define SDK(symbol, value) [[maybe_unused]] constexpr int symbol = value
#endif

namespace testpad {
SDK(WPAD_EXT_DEV_NOT_FOUND,253);
SDK(WPAD_EXT_CORE,0);
SDK(WPAD_EXT_NUNCHUK,1);
SDK(WPAD_EXT_CLASSIC,2);
SDK(WPAD_EXT_MPLUS,5);
SDK(WPAD_EXT_MPLUS_NUNCHUK,6);
SDK(WPAD_EXT_MPLUS_CLASSIC,7);
SDK(WPAD_EXT_PRO_CONTROLLER,31);
SDK(VPAD_READ_NO_SAMPLES,-1);
SDK(VPAD_READ_BUSY,-4);
SDK(KPAD_ERROR_NO_SAMPLES,-1);
SDK(KPAD_ERROR_BUSY,-4);
SDK(WPAD_ERROR_NOT_READY,-2);
SDK(WPAD_ERROR_QUEUE_EMPTY,-7);

Kind family(int ext) {
    switch(ext) {
    case WPAD_EXT_DEV_NOT_FOUND: return Kind::Offline;
    case WPAD_EXT_CORE: case WPAD_EXT_MPLUS: return Kind::Remote;
    case WPAD_EXT_NUNCHUK: case WPAD_EXT_MPLUS_NUNCHUK: return Kind::Nunchuk;
    case WPAD_EXT_CLASSIC: case WPAD_EXT_MPLUS_CLASSIC: return Kind::Classic;
    case WPAD_EXT_PRO_CONTROLLER: return Kind::Pro;
    default: return Kind::Unknown;
    }
}

Read classify(int count,int error,int status) {
    if(error==KPAD_ERROR_NO_SAMPLES || error==KPAD_ERROR_BUSY) return Read::Wait;
    if(error || count<0) return Read::Lost;
    if(count==0 || status==WPAD_ERROR_NOT_READY || status==WPAD_ERROR_QUEUE_EMPTY) return Read::Wait;
    return count==1 && !status ? Read::Good : Read::Lost;
}

// Each mapping is also checked against the SDK during the console build.
#define MAP(name,mask,button) SDK(name,mask); if(raw & name) out |= button
static unsigned gamepad(unsigned raw) {
    unsigned out=0;
    MAP(VPAD_BUTTON_A,0x8000,A);
    MAP(VPAD_BUTTON_B,0x4000,B);
    MAP(VPAD_BUTTON_X,0x2000,X);
    MAP(VPAD_BUTTON_Y,0x1000,Y);
    MAP(VPAD_BUTTON_LEFT,0x800,Left);
    MAP(VPAD_BUTTON_RIGHT,0x400,Right);
    MAP(VPAD_BUTTON_UP,0x200,Up);
    MAP(VPAD_BUTTON_DOWN,0x100,Down);
    MAP(VPAD_BUTTON_ZL,0x80,ZL);
    MAP(VPAD_BUTTON_ZR,0x40,ZR);
    MAP(VPAD_BUTTON_L,0x20,L);
    MAP(VPAD_BUTTON_R,0x10,R);
    MAP(VPAD_BUTTON_PLUS,8,Plus);
    MAP(VPAD_BUTTON_MINUS,4,Minus);
    MAP(VPAD_BUTTON_STICK_R,0x20000,RS);
    MAP(VPAD_BUTTON_STICK_L,0x40000,LS);
    return out;
}
static unsigned remote(unsigned raw) {
    unsigned out=0;
    MAP(WPAD_BUTTON_LEFT,1,Left);
    MAP(WPAD_BUTTON_RIGHT,2,Right);
    MAP(WPAD_BUTTON_DOWN,4,Down);
    MAP(WPAD_BUTTON_UP,8,Up);
    MAP(WPAD_BUTTON_PLUS,16,Plus);
    MAP(WPAD_BUTTON_2,0x100,Two);
    MAP(WPAD_BUTTON_1,0x200,One);
    MAP(WPAD_BUTTON_B,0x400,B);
    MAP(WPAD_BUTTON_A,0x800,A);
    MAP(WPAD_BUTTON_MINUS,0x1000,Minus);
    return out;
}
static unsigned extension(unsigned raw,Kind kind) {
    unsigned out=0;
    if(kind==Kind::Nunchuk) {
        MAP(WPAD_NUNCHUK_BUTTON_C,0x4000,C);
        MAP(WPAD_NUNCHUK_BUTTON_Z,0x2000,Z);
        return out;
    }
#define BOTH(name,mask,button) SDK(WPAD_CLASSIC_BUTTON_##name,mask); MAP(WPAD_PRO_BUTTON_##name,mask,button)
    BOTH(UP,1,Up);
    BOTH(LEFT,2,Left);
    BOTH(ZR,4,ZR);
    BOTH(X,8,X);
    BOTH(A,16,A);
    BOTH(Y,32,Y);
    BOTH(B,64,B);
    BOTH(ZL,128,ZL);
    BOTH(R,0x200,R);
    BOTH(PLUS,0x400,Plus);
    BOTH(MINUS,0x1000,Minus);
    BOTH(L,0x2000,L);
    BOTH(DOWN,0x4000,Down);
    BOTH(RIGHT,0x8000,Right);
    if(kind==Kind::Pro) {
        MAP(WPAD_PRO_BUTTON_STICK_L,0x20000,LS);
        MAP(WPAD_PRO_BUTTON_STICK_R,0x10000,RS);
    }
    return out;
}
Sample decode(Kind kind,unsigned base,unsigned attachment) {
    Sample s;
    s.kind=kind;
    if(kind==Kind::GamePad) s.buttons=gamepad(base);
    else if(kind==Kind::Pro) s.buttons=extension(attachment,kind);
    else if(s.supported()) {
        s.buttons=remote(base);
        if(kind!=Kind::Remote) s.extra=extension(attachment,kind);
    }
    return s;
}

Point cursor(Stick stick,int radius) {
    if(!std::isfinite(stick.x) || !std::isfinite(stick.y)) return {0,0};
    float scale=radius/std::max(1.f,std::hypot(stick.x,stick.y));
    return {int(std::lround(stick.x*scale)),int(std::lround(-stick.y*scale))};
}
int Monitor::first() const {
    for(int i=0;i<5;i++) if(pads[i].supported()) return i;
    return -1;
}
void Monitor::resume(uint64_t now) {
    pads={};
    since.fill(now);
    armed=false;
    if(!locked) selected=-1;
}
void Monitor::update(const Frame& frame,uint64_t now) {
    int pressed=-1;
    touched=-1;
    for(int i=0;i<5;i++) {
        const auto& input=frame[i];
        auto& old=pads[i];
        if(input.result==Read::Hold) { since[i]=now; continue; }
        bool expired=now-since[i]>=250;
        if(input.result==Read::Wait && !expired) continue;
        if(expired) {
            old={};
            if(i==0) armed=false;
        }
        if(input.result!=Read::Good) {
            old={};
            if(i==0) { armed=false; locked=false; }
            continue;
        }
        const auto& s=input.sample;
        if(pressed<0 && s.supported() && old.kind==s.kind && old.extension==s.extension &&
           ((s.buttons & ~old.buttons) || (s.extra & ~old.extra))) pressed=i;
        old=s;
        since[i]=now;
    }
    if(frame[0].result==Read::Good) {
        auto t=pads[0].touch;
        bool start=t.down && armed;
        armed=!t.down;
        int x=t.x-tabStart;
        if(start && t.valid && x>=0 && x<6*tabStep && x%tabStep<tabWidth &&
           t.y>=tabTop && t.y<tabTop+tabHeight) {
            int tab=x/tabStep;
            if(tab==5 || pads[tab].supported()) {
                if(tab==5) {
                    if(locked) { locked=false; selected=first(); }
                    else if(selected>=0 && pads[selected].supported()) locked=true;
                } else { locked=true; selected=tab; }
                // A new contact on a Wiimote-family channel tab reports the
                // channel; Session turns that single event into a lock.
                if(tab>=1 && tab<=4) {
                    const Kind k=pads[tab].kind;
                    if(k==Kind::Remote || k==Kind::Nunchuk || k==Kind::Classic) touched=tab;
                }
                return;
            }
        }
    }
    if(locked) return;
    if(pressed>=0) selected=pressed;
    else if(selected<0 || !pads[selected].supported()) selected=first();
}
}
