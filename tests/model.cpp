#include "control_style.hpp"

#include "resolution.hpp"
#include "model.hpp"
#include <cstdlib>
#include <cstdio>
using namespace testpad;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)

int main() {
    CHECK(family(0)==Kind::Remote && family(5)==family(0));
    CHECK(family(1)==Kind::Nunchuk && family(6)==family(1));
    CHECK(family(2)==Kind::Classic && family(7)==family(2));
    CHECK(family(31)==Kind::Pro && family(3)==Kind::Unknown);
    constexpr unsigned pad[]={0x8000,0x4000,0x2000,0x1000,0x800,0x400,0x200,0x100,
                              8,4,0x20,0x10,0x80,0x40,0x40000,0x20000};
    constexpr unsigned pro[]={16,64,8,32,2,0x8000,1,0x4000,0x400,0x1000,0x2000,0x200,128,4,0x20000,0x10000};
    for(int i=0;i<16;i++) {
        CHECK(decode(Kind::GamePad,pad[i]).buttons==(1u<<i));
        CHECK(decode(Kind::Pro,~0u,pro[i]).buttons==(1u<<i));
        CHECK(decode(Kind::Classic,0,pro[i]).extra==(i<14?1u<<i:0));
    }
    CHECK(decode(Kind::GamePad,~0u).buttons==65535);
    CHECK(decode(Kind::Pro,0,~0u).buttons==65535);
    CHECK(decode(Kind::Remote,0x1f1f).buttons==(A|B|One|Two|Plus|Minus|Left|Up|Right|Down));
    auto n=decode(Kind::Nunchuk,0x809,0x600f);
    CHECK(n.buttons==(Up|Left|A) && n.extra==(C|Z));
    CHECK(!decode(Kind::Nunchuk,0,1).extra);
    auto c=decode(Kind::Classic,0x800,16);
    CHECK(c.buttons==A && c.extra==A);
    CHECK(cursor({},34).x==0 && cursor({-1,0},34).x==-34 && cursor({1.2f,0},34).x==34);
    CHECK(cursor({0,.5f},34).y==-17);
    auto diagonal=cursor({1,1},33);
    CHECK(diagonal.x==23 && diagonal.y==-23);
    CHECK(family(253)==Kind::Offline);
    CHECK(classify(1,0)==Read::Good && classify(0,0)==Read::Wait);
    CHECK(classify(0,-1)==Read::Wait && classify(0,-4)==Read::Wait);
    CHECK(classify(1,0,-1)==Read::Lost && classify(1,0,-2)==Read::Wait);
    CHECK(classify(0,-2)==Read::Lost && classify(1,-5)==Read::Lost);

    Frame f{};
    f[0]={Read::Good,decode(Kind::GamePad,0)};
    f[1]={Read::Good,c};
    f[2]={Read::Good,n};
    Monitor m;
    m.update(f,0);
    CHECK(m.selected==0 && m.pads[1].buttons==A);
    f[1].sample.extra=0;
    f[2].sample.left.x=.001f;
    m.update(f,1);
    m.update(f,2); // No visible transition between two identical samples.
    CHECK(m.selected==0 && m.pads[2].left.x==.001f);
    f[1].sample.extra=A;
    f[2].sample.buttons|=B;
    m.update(f,3);
    CHECK(m.selected==1);
    f[1].result=Read::Lost;
    f[2].sample.buttons|=One;
    m.update(f,4);
    CHECK(m.selected==2);
    f[2].result=Read::Wait;
    m.update(f,253);
    CHECK(m.selected==2);
    m.update(f,254);
    CHECK(m.selected==0 && !m.pads[2].buttons);
    f[2].result=Read::Good;
    m.update(f,255);
    CHECK(m.selected==0);
    f[2].sample=c;
    m.update(f,256);
    CHECK(m.selected==0 && m.pads[2].kind==Kind::Classic);

    auto& t=f[0].sample.touch;
    t={true,true,310,30};
    f[0].sample.buttons=A;
    m.update(f,257);
    CHECK(m.locked && m.selected==2);
    t.x=742;
    m.update(f,258);
    t.valid=false;
    m.update(f,259);
    t.valid=true;
    m.update(f,260);
    CHECK(m.locked);
    f[2].result=Read::Lost;
    m.update(f,261);
    CHECK(m.locked && !m.pads[2].supported());
    f[2].result=Read::Good;
    m.resume(1500);
    m.update(f,1501);
    CHECK(m.locked && m.selected==2);
    t.down=false;
    m.update(f,1502);
    t.down=true;
    f[2].sample.extra=B;
    m.update(f,1503);
    CHECK(!m.locked && m.selected==0);
    t.down=false;
    m.update(f,1504);
    t={true,true,310,30};
    m.update(f,1505);
    CHECK(m.locked);
    m.resume(3000);
    f[0].result=Read::Wait;
    m.update(f,3249);
    CHECK(m.locked);
    m.update(f,3250);
    CHECK(!m.locked && m.selected==2);
    f[2].sample=decode(Kind::Unknown,0);
    m.update(f,3251);
    CHECK(m.selected==-1);

    f[0]={Read::Good,decode(Kind::GamePad,0)};
    f[2]={Read::Good,decode(Kind::Classic,0)};
    f[2].sample.extension=2;
    m.update(f,3260);
    t={true,false,310,30};
    f[2].sample.extension=7;
    f[2].sample.extra=A;
    m.update(f,3261);
    CHECK(m.selected==0);
    t.valid=true;
    m.update(f,3262);
    CHECK(!m.locked);
    t.down=false;
    f[2].sample.extra=B;
    m.update(f,3600);
    CHECK(m.selected==0);
    f[1]={Read::Good,n};
    m.update(f,3601);
    f[2].sample.extra=X;
    t={true,true,170,30};
    m.update(f,3602);
    CHECK(m.locked && m.selected==1);
    f[0].result=Read::Lost;
    m.update(f,3603);
    CHECK(!m.locked);

    // A new contact on a Wiimote-family channel tab reports that
    // channel once through Monitor::touched (Session turns it into the
    // source lock). GamePad and Auto tabs, Pro and unsupported kinds never
    // report, and a held or sliding contact never re-reports.
    {
        Frame g{};
        g[0]={Read::Good,decode(Kind::GamePad,0)};
        g[1]={Read::Good,decode(Kind::Remote,0)};
        g[2]={Read::Good,decode(Kind::Nunchuk,0)};
        g[3]={Read::Good,decode(Kind::Classic,0)};
        g[4]={Read::Good,decode(Kind::Pro,0)};
        Monitor m;
        m.update(g,0);
        CHECK(m.touched==-1);
        auto& t=g[0].sample.touch;
        // GamePad tab (x=40): first contact, never reported.
        t={true,true,40,30};
        m.update(g,10);
        CHECK(m.touched==-1 && m.locked && m.selected==0);
        // Slide to the Remote tab while held: not a new contact.
        t.x=200; // x-12=188 -> tab 1, 48 < 134.
        m.update(g,20);
        CHECK(m.touched==-1 && m.locked && m.selected==0);
        t={};
        m.update(g,30);
        // New contact on the Remote channel: reported once.
        t={true,true,200,30};
        m.update(g,40);
        CHECK(m.touched==1 && m.locked && m.selected==1);
        m.update(g,50); // Still held: no second report.
        CHECK(m.touched==-1);
        t={};
        m.update(g,60);
        // Nunchuk channel 2 (x=340).
        t={true,true,340,30};
        m.update(g,70);
        CHECK(m.touched==2 && m.selected==2);
        t={};
        m.update(g,80);
        // Classic channel 3 (x=480).
        t={true,true,480,30};
        m.update(g,90);
        CHECK(m.touched==3 && m.selected==3);
        t={};
        m.update(g,100);
        // Pro channel 4 (x=620): locks like any pad, never reported.
        t={true,true,620,30};
        m.update(g,110);
        CHECK(m.touched==-1 && m.locked && m.selected==4);
        t={};
        m.update(g,120);
        // Auto tab (x=760): no lock, no report.
        t={true,true,760,30};
        m.update(g,130);
        CHECK(m.touched==-1 && !m.locked);
        t={};
        m.update(g,140);
    }
    {
        // Unsupported kind on a channel tab: no lock, no report.
        Frame h{};
        h[0]={Read::Good,decode(Kind::GamePad,0)};
        h[3]={Read::Good,decode(Kind::Unknown,0)};
        Monitor u;
        u.update(h,0);
        h[0].sample.touch={true,true,480,30};
        u.update(h,10);
        CHECK(u.touched==-1 && !u.locked && u.selected==0);
    }

}

namespace {
using testpad::Resolution;
constexpr auto fullHD=Resolution::tv(1920,1080);
static_assert(fullHD.x(854)==1920 && fullHD.y(480)==1080);
static_assert(fullHD.x(427)==960 && fullHD.y(240)==540);
static_assert(fullHD.y(19)==43 && fullHD.logicalWidth(1920)==854);
static_assert(Resolution::tv(1280,720).y(19)==29);
static_assert(Resolution::tv(854,480).x(853)==853);
static_assert(Resolution::tv(0,0).height==720);
}

static_assert(testpad::ControlStyle{false,false}.index()==0);
static_assert(testpad::ControlStyle{true,false}.index()==1);
static_assert(testpad::ControlStyle{false,true}.index()==2);
static_assert(testpad::ControlStyle{true,true}.index()==3);
