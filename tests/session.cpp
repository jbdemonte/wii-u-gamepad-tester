#include "session.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace testpad;
using namespace testpad::diag;

#define CHECK(expr) do { if(!(expr)) { std::fprintf(stderr,"%d %s\n",__LINE__,#expr); std::abort(); } } while(false)

struct Fixture {
    Session s;
    Frame frame{};
    Monitor monitor;
    std::array<GcPort,4> ports{};
    SensorFrame sensors{};
    uint64_t now=0;
    Action step(int dt=16,bool fresh=true) {
        now+=dt;
        for(auto& sample:sensors) if(sample.valid) sample.timestamp=now;
        Frame visible=frame;
        if(s.page!=Page::Live) visible[0].sample.touch={};
        monitor.update(visible,now);
        return s.update(monitor,frame,ports,fresh,now,sensors);
    }
    void release() {
        for(auto& input:frame) {
            input.sample.buttons=input.sample.extra=0;
            input.sample.touch={};
        }
        for(auto& p:ports) p.buttons=0;
        step();
    }
    Action press(unsigned bits,int slot=0) {
        release();
        frame[slot].sample.buttons=bits;
        return step();
    }
    Action tap(int x,int y) {
        release();
        frame[0].sample.touch={true,true,x,y};
        return step();
    }
    Action choose(int index) {
        CHECK(s.page==Page::Menu);
        return tap(menuX+menuStepX*(index%2),menuY+menuStepY*(index/2));
    }
    void open() {
        frame[0]={Read::Good,{}};
        frame[0].sample.kind=Kind::GamePad;
        tap(testsX0,testsY0);
        CHECK(s.page==Page::Menu);
    }
    void openRemote(int slot=1,Kind kind=Kind::Classic,int extension=2) {
        frame[0]={Read::Good,{}};
        frame[0].sample.kind=Kind::GamePad;
        frame[slot]={Read::Good,{}};
        frame[slot].sample.kind=kind;
        frame[slot].sample.extension=extension;
        step();
        frame[slot].sample.buttons=Plus|Minus;
        step();
        step(1000);
        frame[slot].sample.buttons=0;
        step();
        CHECK(s.page==Page::Menu && s.source==slot);
    }
    void feedTilt(Vec3 raw,int ms) {
        sensors[1].valid=true;
        sensors[1].acc=raw;
        for(int elapsed=0;elapsed<ms;elapsed+=16) step(16);
    }
    void feedNunchuk(Vec3 raw,int ms) {
        sensors[1].valid=true;
        sensors[1].nunchukAccValid=true;
        sensors[1].nunchukAcc=raw;
        for(int elapsed=0;elapsed<ms;elapsed+=16) step(16);
    }
};

static const Vec3 flatAcc{0,-1,0};
// Convention: gravityToFrame inverts the raw X, so lowering the
// right edge is raw X negative (roll +30 validates Droite) and the left
// edge is raw X positive (roll -30 validates Gauche).
static const Vec3 rightAcc{-0.5f,-0.8660254f,0};
static const Vec3 leftAcc{0.5f,-0.8660254f,0};

static bool sameMat3(const Mat3& a,const Mat3& b) {
    for(int i=0;i<3;i++) for(int j=0;j<3;j++)
        if(std::fabs(a.m[i][j]-b.m[i][j])>2e-3f) return false;
    return true;
}

int main() {
    Fixture f;
    auto& s=f.s;
    auto& pad=f.frame[0].sample;
    f.open();
    CHECK(s.available(Page::Touch,f.monitor) && !s.available(Page::Speaker,f.monitor));
    f.press(A);
    CHECK(s.page==Page::Buttons);
    f.step();
    f.release();
    CHECK(!s.buttons.total());
    f.press(A|B);
    f.release();
    CHECK(s.page==Page::Buttons && s.buttons.total()==2);
    f.tap(actionX0,actionY0);
    CHECK(!s.buttons.total());
    f.press(Plus|Minus);
    f.step(999);
    CHECK(s.progress==999);
    f.step(1);
    f.step(1000);
    CHECK(s.page==Page::Menu);
    f.choose(4);
    f.tap(actionX0,actionY0);
    f.step(900);
    CHECK(s.page==Page::Lcd && s.lcd.color==LcdColor::Black);
    f.tap(42,42);
    f.release();
    CHECK(s.lcd.color==LcdColor::White);
    f.tap(42,42);
    pad.buttons=A;
    f.step(800);
    CHECK(s.page==Page::Menu);
    f.choose(5);
    f.step();
    CHECK(!s.grid.total());
    f.tap(853,479);
    CHECK(s.grid.total()==1);
    f.step(2000);
    CHECK(s.page==Page::Summary);
    f.press(X);
    CHECK(s.page==Page::Touch && s.grid.total()==1);
    f.press(B);
    f.press(A);
    CHECK(s.page==Page::Touch && !s.grid.total());
    f.press(B);
    f.press(B);
    f.choose(6);
    CHECK(f.press(A)==Action::Pulse);
    CHECK(f.step()==Action::None);
    CHECK(f.press(B)==Action::Stop);
    f.press(B);
    CHECK(s.page==Page::Live);

    // Remote classic: Motion opens Tilt without any activation, Infrared opens
    // the Point tab, and a real icon/kind change is still a source loss.
    {
        Fixture r;
        auto& remote=r.frame[1];
        r.frame[0]={Read::Good,{}};
        r.frame[0].sample.kind=Kind::GamePad;
        remote={Read::Good,{}};
        remote.sample.kind=Kind::Classic;
        remote.sample.extension=2;
        r.step();
        remote.sample.buttons=Plus;
        remote.sample.extra=Minus;
        r.step();
        r.step(1100);
        CHECK(r.s.page==Page::Live);
        r.release();
        remote.sample.extra=Plus|Minus;
        r.step();
        r.step(1000);
        CHECK(r.s.page==Page::Menu && r.s.source==1 && r.s.available(Page::Speaker,r.monitor));
        CHECK(r.choose(2)==Action::None);
        CHECK(r.s.page==Page::Motion && r.s.motionTab==MotionTab::Tilt);
        r.sensors[1].modeTransition=true;
        remote.sample.extension=7; // Same family SDK mode transition: tolerated.
        CHECK(r.step()==Action::None && r.s.page==Page::Motion);
        CHECK(r.press(A,1)==Action::None); // Tilt restart, no Reference.
        CHECK(r.press(B,1)==Action::Stop && r.s.page==Page::Menu && r.s.source==1);
        CHECK(r.choose(3)==Action::StartIR);
        CHECK(r.s.page==Page::Motion && r.s.motionTab==MotionTab::Point);
        CHECK(r.press(B,1)==Action::Stop);
        CHECK(r.press(B,1)==Action::None && r.s.page==Page::Live && r.s.source==-1);
        r.openRemote(1,Kind::Classic,7);
        r.choose(7);
        CHECK(r.press(A)==Action::Play);
        remote=r.frame[1];
        remote.sample.kind=Kind::Nunchuk;
        CHECK(r.step()==Action::Stop && r.s.page==Page::Live);
    }

    {
        Fixture g;
        auto& port=g.ports[2];
        port.valid=port.present=port.wired=port.motor=true;
        port.buttons=Plus;
        g.step();
        g.step(1200);
        CHECK(g.s.page==Page::Live);
        g.release();
        port.buttons=Plus;
        g.step();
        g.step(1000);
        CHECK(g.s.page==Page::Menu && g.s.source==7);
        port.buttons=A;
        g.step();
        CHECK(g.s.page==Page::Buttons);
        port.buttons=Plus;
        g.step();
        g.release();
        CHECK(g.s.buttons.countOf(Plus)==1);
        port.buttons=Plus;
        g.step();
        g.step(1000);
        port.buttons=Right;
        g.step();
        port.buttons=A;
        g.step();
        CHECK(g.s.page==Page::Sticks);
        port.analog={130,127,255,128,50,175};
        g.step();
        CHECK(g.s.left.position.x==2 && g.s.right.position.x==127);
        float a,b;
        CHECK(g.s.r.range(a,b) && a==175 && b==175);
        port.analog[0]=255;
        g.step(16,false);
        CHECK(g.s.left.position.x==2);
        port={};
        CHECK(g.step()==Action::Stop && g.s.page==Page::Live);
    }

    {
        Fixture p;
        p.open();
        p.ports[3].present=p.ports[3].valid=p.ports[3].wavebird=true;
        p.choose(8);
        CHECK(p.s.page==Page::Ports);
        p.tap(portX+portStepX,portY+portStepY);
        CHECK(p.s.source==8 && !p.s.available(Page::Rumble,p.monitor));
        p.s.reset();
        CHECK(p.s.source==-1 && !p.s.ports[3].present);
    }

    {
        Fixture m;
        CHECK(m.s.motionAvailable(Kind::GamePad));
        CHECK(m.s.motionAvailable(Kind::Remote));
        CHECK(m.s.motionAvailable(Kind::Nunchuk));
        CHECK(m.s.motionAvailable(Kind::Classic));
        CHECK(!m.s.motionAvailable(Kind::Pro));
        CHECK(!m.s.motionAvailable(Kind::Unknown));
        CHECK(!m.s.motionAvailable(Kind::Offline));
        m.frame[0]={Read::Good,{}};
        m.step();
        CHECK(m.tap(motionX0,motionY0)==Action::None && m.s.page==Page::Live);
        m.frame[0].sample.kind=Kind::Pro;
        m.step();
        CHECK(m.tap(motionX0,motionY0)==Action::None && m.s.page==Page::Live);
        m.frame[0].sample.kind=Kind::GamePad;
        CHECK(m.step()==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX0-1,motionY0)==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX1+1,motionY0)==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX0,motionY0-1)==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX1,motionY1+1)==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX0,motionY0)==Action::None && m.s.page==Page::Motion && m.s.source==0);
        CHECK(m.step()==Action::None && m.s.page==Page::Motion);
        CHECK(m.press(A)==Action::None && m.s.page==Page::Motion);
        // Opened from the home page, so B and Back return to the home page.
        CHECK(m.press(B)==Action::Stop && m.s.page==Page::Live && m.s.source==-1);
        CHECK(m.step(300)==Action::None && m.s.page==Page::Live);
        CHECK(m.tap(motionX1,motionY1)==Action::None && m.s.page==Page::Motion);
        CHECK(m.step(300)==Action::None && m.s.page==Page::Motion);
        CHECK(m.tap(motionX1,motionY1)==Action::Stop && m.s.page==Page::Live);
        CHECK(m.step(300)==Action::None && m.s.page==Page::Live);
    }

    {
        Fixture r;
        r.frame[0]={Read::Good,{}};
        r.frame[1]={Read::Good,{}};
        r.frame[1].sample.kind=Kind::Remote;
        r.frame[1].sample.extension=0;
        r.step();
        CHECK(r.tap(motionX0,motionY0)==Action::None);
        CHECK(r.s.page==Page::Motion && r.s.source==1 && r.s.motionTab==MotionTab::Tilt);
        CHECK(r.step()==Action::None && r.s.page==Page::Motion);
        CHECK(r.press(A,1)==Action::None);
        // Changing tabs keeps the way back to the home page.
        CHECK(r.press(Right,1)==Action::StartIR && r.s.motionTab==MotionTab::Point);
        CHECK(r.press(B,1)==Action::Stop && r.s.page==Page::Live && r.s.source==-1);
        // The + and − shortcut still opens Tests from there.
        CHECK(r.tap(motionX0,motionY0)==Action::None && r.s.page==Page::Motion);
        r.frame[1].sample.buttons=Plus|Minus;
        r.step();
        CHECK(r.step(1000)==Action::Stop && r.s.page==Page::Menu && r.s.source==1);
        r.release();
        // The same test opened from Tests returns to Tests.
        CHECK(r.choose(2)==Action::None && r.s.page==Page::Motion);
        CHECK(r.press(B,1)==Action::Stop && r.s.page==Page::Menu && r.s.focus==2);
        CHECK(r.press(B,1)==Action::None && r.s.page==Page::Live && r.s.source==-1);
    }

    {
        Fixture q;
        q.frame[0]={Read::Good,{}};
        q.frame[1]={Read::Good,{}};
        q.frame[1].sample.kind=Kind::Remote;
        q.frame[1].sample.extension=0;
        q.step();
        q.frame[1].sample.buttons=Plus|Minus;
        q.step();
        q.step(1000);
        CHECK(q.s.page==Page::Menu && q.s.source==1);
        q.release();
        CHECK(q.press(Down,1)==Action::None);
        CHECK(q.press(A,1)==Action::None);
        CHECK(q.s.page==Page::Motion && q.s.source==1 &&
              q.s.motionTab==MotionTab::Tilt);
    }

    // Wiimote family Tests menu: shared destination table, labels and
    // availability, closed cells skipped, touch on dimmed cells ignored and
    // focus restored to the origin cell.
    {
        Fixture w;
        w.openRemote(1,Kind::Remote,0);
        CHECK(wiimoteMenuFamily(Kind::Remote) && wiimoteMenuFamily(Kind::Nunchuk) &&
              wiimoteMenuFamily(Kind::Classic));
        CHECK(!wiimoteMenuFamily(Kind::GamePad) && !wiimoteMenuFamily(Kind::Pro));
        CHECK(wiimoteMenuDestination(0).word==Word::MenuButtons);
        CHECK(wiimoteMenuDestination(1).word==Word::MenuSticks);
        CHECK(wiimoteMenuDestination(2).word==Word::MenuTilt3D);
        CHECK(wiimoteMenuDestination(2).page==Page::Motion);
        CHECK(wiimoteMenuDestination(2).tab==MotionTab::Tilt);
        CHECK(wiimoteMenuDestination(3).word==Word::MenuIrPointer);
        CHECK(wiimoteMenuDestination(3).tab==MotionTab::Point);
        CHECK(wiimoteMenuDestination(4).word==Word::MenuConnection);
        CHECK(wiimoteMenuDestination(5).word==Word::MenuGyroscope);
        CHECK(wiimoteMenuDestination(5).tab==MotionTab::MotionPlus);
        CHECK(wiimoteMenuDestination(6).word==Word::MenuRumble);
        CHECK(wiimoteMenuDestination(7).word==Word::MenuSpeaker);
        CHECK(wiimoteMenuDestination(8).word==Word::MenuPorts);
        CHECK(wiimoteMenuDestination(9).page==Page::Live);
        CHECK(menuPage(5,Kind::Remote)==Page::Motion);
        CHECK(menuPage(5,Kind::Nunchuk)==Page::Motion);
        CHECK(menuPage(5,Kind::GamePad)==Page::Touch);
        CHECK(menuPage(4,Kind::Remote)==Page::Connection);
        CHECK(w.s.focus==0);
        CHECK(w.s.menuCellAvailable(0,w.monitor));
        CHECK(!w.s.menuCellAvailable(1,w.monitor)); // No stick on a Remote.
        // Right tries the next cell of the row and stays if it is closed.
        CHECK(w.press(Right,1)==Action::None && w.s.focus==0);
        // Touching a dimmed cell changes neither focus nor page.
        CHECK(w.tap(menuX+menuStepX,menuY)==Action::None);
        CHECK(w.s.page==Page::Menu && w.s.focus==0);
        // Touching an available cell opens it directly.
        CHECK(w.press(Down,1)==Action::None && w.s.focus==2);
        // Details: Rumble is row 3 left (index 6); origin focus restored.
        CHECK(w.press(Down,1)==Action::None && w.s.focus==4);
        CHECK(w.press(Down,1)==Action::None && w.s.focus==6);
        CHECK(w.press(A,1)==Action::None && w.s.page==Page::Rumble);
        CHECK(w.press(B,0)==Action::Stop && w.s.page==Page::Menu && w.s.focus==6);
        // Left/right stays if the neighbour is closed.
        CHECK(w.press(Left,1)==Action::None && w.s.focus==6);
        CHECK(w.press(Right,1)==Action::None && w.s.focus==7);
        // Column wrap skips the closed cell 1 at the top of column 1.
        CHECK(w.press(Left,1)==Action::None && w.s.focus==6);
        CHECK(w.press(Right,1)==Action::None && w.s.focus==7);
        w.s.focus=3; // Pointer cell, column 1 row 1.
        CHECK(w.press(Up,1)==Action::None && w.s.focus==9); // Skips closed 1.
        CHECK(w.press(Down,1)==Action::None && w.s.focus==3);
        CHECK(w.press(Down,1)==Action::None && w.s.focus==5);
        CHECK(w.press(Down,1)==Action::None && w.s.focus==7);
        CHECK(w.press(Down,1)==Action::None && w.s.focus==9);
        CHECK(w.press(Down,1)==Action::None && w.s.focus==3);
        // Touch on dimmed cell 1 does nothing even while focused on 3.
        CHECK(w.tap(menuX+menuStepX,menuY)==Action::None);
        CHECK(w.s.page==Page::Menu && w.s.focus==3);
        // Ports cell records and restores cell 8.
        w.s.focus=8;
        CHECK(w.press(A,1)==Action::None && w.s.page==Page::Ports);
        CHECK(w.press(B,1)==Action::None && w.s.page==Page::Menu && w.s.focus==8);
        // Focus on cell 5 (Gyroscope) does not request MotionPlus.
        w.s.focus=4;
        CHECK(w.press(Right,1)==Action::None);
        CHECK(w.s.focus==5 && w.s.page==Page::Menu && !w.s.mplusRequested);
        CHECK(w.s.motionTab==MotionTab::Tilt);
    }

    // Nunchuk/Classic expose Sticks; Remote does not. Destination table
    // drives direct opening of the three motion tabs.
    {
        Fixture n;
        n.openRemote(1,Kind::Nunchuk,1);
        CHECK(n.s.menuCellAvailable(1,n.monitor));
        CHECK(n.choose(2)==Action::None);
        CHECK(n.s.page==Page::Motion && n.s.motionTab==MotionTab::Tilt);
        CHECK(!n.s.mplusRequested);
        CHECK(n.press(B,1)==Action::Stop && n.s.page==Page::Menu && n.s.focus==2);
        n.s.focus=3;
        CHECK(n.press(A,1)==Action::StartIR);
        CHECK(n.s.page==Page::Motion && n.s.motionTab==MotionTab::Point);
        CHECK(n.press(B,1)==Action::Stop && n.s.page==Page::Menu && n.s.focus==3);
        n.s.focus=5;
        CHECK(n.press(A,1)==Action::StartMotion);
        CHECK(n.s.page==Page::Motion && n.s.motionTab==MotionTab::MotionPlus);
        CHECK(n.s.mplusRequested);
        CHECK(n.step()==Action::None); // Held A does not repeat on the next page.
        CHECK(n.press(B,1)==Action::Stop && n.s.page==Page::Menu && n.s.focus==5);
    }

    // Motion tabs: extension keys ignored, Remote and GamePad Left/Right,
    // touch tabs, held inputs, unified transitions and sensor release.
    {
        Fixture w;
        w.openRemote(1,Kind::Nunchuk,1);
        CHECK(w.choose(2)==Action::None);
        CHECK(w.s.page==Page::Motion && w.s.motionTab==MotionTab::Tilt);
        CHECK(w.s.available(Page::Infrared,w.monitor));
        auto& remote=w.frame[1].sample;
        w.release();
        remote.extra=A|Left|Right|One; // Extension keys never command the remote.
        CHECK(w.step()==Action::None);
        CHECK(w.s.motionTab==MotionTab::Tilt && !w.s.details);
        // Tilt -> Point starts IR; held Right does not repeat.
        CHECK(w.press(Right,1)==Action::StartIR);
        CHECK(w.s.motionTab==MotionTab::Point);
        CHECK(w.step()==Action::None && w.s.motionTab==MotionTab::Point);
        // Point -> MotionPlus by Right: one explicit request even via arbiter.
        CHECK(w.press(Right,1)==Action::StartMotion);
        CHECK(w.s.motionTab==MotionTab::MotionPlus && w.s.mplusRequested);
        CHECK(w.step()==Action::None && w.s.motionTab==MotionTab::MotionPlus);
        // MotionPlus -> Tilt by Right wrap stops the sensor.
        CHECK(w.press(Right,1)==Action::Stop && w.s.motionTab==MotionTab::Tilt);
        // Tilt -> MotionPlus by Left wrap requests once; no Play at focus.
        CHECK(w.press(Left,1)==Action::StartMotion);
        CHECK(w.s.motionTab==MotionTab::MotionPlus && w.s.mplusRequested);
        CHECK(w.step()==Action::None);
        // MotionPlus -> Point by Left starts IR (arbiter releases MotionPlus).
        CHECK(w.press(Left,1)==Action::StartIR && w.s.motionTab==MotionTab::Point);
        // Point -> Tilt by Left stops IR.
        CHECK(w.press(Left,1)==Action::Stop && w.s.motionTab==MotionTab::Tilt);
        // GamePad D-pad switches tabs too; GamePad A acts in the three tabs.
        CHECK(w.press(Right,0)==Action::StartIR && w.s.motionTab==MotionTab::Point);
        CHECK(w.press(Right,0)==Action::StartMotion &&
              w.s.motionTab==MotionTab::MotionPlus);
        CHECK(w.press(Left,0)==Action::StartIR && w.s.motionTab==MotionTab::Point);
        CHECK(w.press(Left,0)==Action::Stop && w.s.motionTab==MotionTab::Tilt);
        // Touch tabs, inclusive edges.
        CHECK(w.tap(tabX0[1],tabY0)==Action::StartIR);
        CHECK(w.s.motionTab==MotionTab::Point);
        CHECK(w.tap(tabX1[2],tabY1)==Action::StartMotion);
        CHECK(w.s.motionTab==MotionTab::MotionPlus);
        CHECK(w.tap(tabX0[0],tabY0)==Action::Stop);
        CHECK(w.s.motionTab==MotionTab::Tilt);
        // A held touch on a tab fires once only.
        w.release();
        w.frame[0].sample.touch={true,true,tabX0[1]+4,tabY0+4};
        CHECK(w.step()==Action::StartIR && w.s.motionTab==MotionTab::Point);
        CHECK(w.step()==Action::None && w.s.motionTab==MotionTab::Point);
        w.release();
        CHECK(w.press(Left,1)==Action::Stop && w.s.motionTab==MotionTab::Tilt);
        // Details: remote 1 or GamePad X, A ignored, tab change closes it.
        CHECK(w.press(One,1)==Action::None && w.s.details);
        CHECK(w.press(A,1)==Action::None); // A ignored in Details.
        CHECK(w.press(A,0)==Action::None); // GamePad A ignored in Details.
        CHECK(w.press(One,1)==Action::None && !w.s.details);
        CHECK(w.press(X,0)==Action::None && w.s.details);
        CHECK(w.press(X,0)==Action::None && !w.s.details);
        CHECK(w.tap(300,445)==Action::None && w.s.details);
        CHECK(w.press(Right,1)==Action::StartIR); // Tab change closes Details.
        CHECK(w.s.motionTab==MotionTab::Point && !w.s.details);
        // No Details on Point.
        CHECK(w.press(One,1)==Action::None && !w.s.details);
        CHECK(w.press(X,0)==Action::None && !w.s.details);
        // Point -> MotionPlus: explicit request, Details works and B returns
        // to the Gyroscope cell (index 5) even from Details.
        CHECK(w.press(Right,1)==Action::StartMotion &&
              w.s.motionTab==MotionTab::MotionPlus && !w.s.details);
        CHECK(w.press(One,1)==Action::None && w.s.details);
        CHECK(w.press(X,0)==Action::None && !w.s.details);
        CHECK(w.press(X,0)==Action::None && w.s.details);
        CHECK(w.press(B,0)==Action::Stop && w.s.page==Page::Menu && w.s.focus==5);
        // No Details on Point.
        w.s.focus=3;
        CHECK(w.press(A,1)==Action::StartIR && w.s.motionTab==MotionTab::Point);
        CHECK(w.press(One,1)==Action::None && !w.s.details);
        CHECK(w.press(X,0)==Action::None && !w.s.details);
        CHECK(w.tap(300,445)==Action::None && !w.s.details);
        // On Point, remote A and GamePad A restart the pointer test.
        w.sensors[1].valid=true;
        w.sensors[1].pointerValid=true;
        w.sensors[1].pointerX=0.6f;
        w.sensors[1].pointerY=-0.5f;
        for(int i=0;i<20;i++) w.step(16);
        CHECK(w.s.pointer.targets()[1]);
        CHECK(w.press(A,1)==Action::None);
        CHECK(w.s.pointer.doneCount()==0);
        for(int i=0;i<20;i++) w.step(16);
        CHECK(w.s.pointer.targets()[1]);
        CHECK(w.press(A,0)==Action::None);
        CHECK(w.s.pointer.doneCount()==0);
        CHECK(w.tap(650,445)==Action::None);
        // Back touch restores the originating motion cell.
        CHECK(w.tap(10,440)==Action::Stop);
        CHECK(w.s.page==Page::Menu && w.s.focus==3);
        // B from any controller returns to Tests from Details too.
        w.s.focus=2;
        CHECK(w.press(A,1)==Action::None && w.s.motionTab==MotionTab::Tilt);
        w.press(One,1);
        CHECK(w.s.details);
        CHECK(w.press(B,0)==Action::Stop && w.s.page==Page::Menu && w.s.focus==2);
        // B restores cell 3 from Point and cell 5 from MotionPlus.
        w.s.focus=3;
        CHECK(w.press(A,1)==Action::StartIR && w.s.motionTab==MotionTab::Point);
        CHECK(w.press(B,1)==Action::Stop && w.s.page==Page::Menu && w.s.focus==3);
        w.s.focus=5;
        CHECK(w.press(A,1)==Action::StartMotion &&
              w.s.motionTab==MotionTab::MotionPlus);
        CHECK(w.press(B,1)==Action::Stop && w.s.page==Page::Menu && w.s.focus==5);
    }

    {
        Fixture t;
        t.openRemote(1,Kind::Nunchuk,1);
        t.choose(2);
        t.feedTilt(flatAcc,480);
        CHECK(!t.s.tilt.reference);
        t.feedTilt(flatAcc,64);
        CHECK(t.s.tilt.reference);
        t.feedNunchuk(rightAcc,720);
        CHECK(t.s.nunPose.roll>25 && !t.s.tilt.doneCount());
        auto frozen=t.s.nunPose.pose;
        t.feedNunchuk({0,-1.35f,0},300);
        CHECK(sameMat3(frozen,t.s.nunPose.pose));
        t.feedTilt(rightAcc,720);
        CHECK(t.s.tilt.acquired[1]);
        t.press(A,1);
        CHECK(!t.s.tilt.reference && !t.s.tilt.doneCount());
        t.feedTilt(flatAcc,1200);
        t.press(One,1);
        t.feedTilt(leftAcc,720);
        CHECK(t.s.remotePose.roll<-20 && !t.s.tilt.doneCount());
        t.press(One,1);
        CHECK(t.s.tilt.reference);
    }

    // The references survive a switch between the three Motion
    // tabs (only the running timers are interrupted), and a new touch on a
    // Wiimote-family channel tab locks that source from the Live page.
    {
        Fixture r;
        r.openRemote(1,Kind::Remote,0);
        r.choose(2);
        r.feedTilt(flatAcc,1010);
        r.feedTilt(flatAcc,850);
        CHECK(r.s.tilt.reference);
        r.feedTilt(rightAcc,700);
        r.feedTilt(flatAcc,450);
        CHECK(r.s.tilt.doneCount()==1);
        r.frame[1].sample.buttons=Right; // Tilt -> Point tab.
        CHECK(r.step()==Action::StartIR);
        CHECK(r.s.motionTab==MotionTab::Point && r.s.tilt.reference);
        r.frame[1].sample.buttons=0;
        r.step();
        r.frame[1].sample.buttons=Right; // Point -> MotionPlus.
        CHECK(r.step()==Action::StartMotion);
        CHECK(r.s.motionTab==MotionTab::MotionPlus && r.s.tilt.reference);
        r.frame[1].sample.buttons=0;
        r.step();
        r.frame[1].sample.buttons=Left; // MotionPlus -> Point (wrap).
        CHECK(r.step()==Action::StartIR);
        r.frame[1].sample.buttons=0;
        r.step();
        r.frame[1].sample.buttons=Left; // Point -> Tilt (wrap).
        CHECK(r.step()==Action::Stop);
        CHECK(r.s.motionTab==MotionTab::Tilt && r.s.tilt.reference);
        CHECK(r.s.tilt.doneCount()==1); // Gestures kept as well.
        // Leaving the Motion page erases the tests.
        r.press(B,0);
        CHECK(r.s.page==Page::Menu);
        CHECK(!r.s.tilt.reference && r.s.tilt.doneCount()==0);

        Fixture k;
        k.frame[0]={Read::Good,{}};
        k.frame[0].sample.kind=Kind::GamePad;
        k.frame[2]={Read::Good,{}};
        k.frame[2].sample.kind=Kind::Classic;
        k.frame[2].sample.extension=2;
        k.step();
        CHECK(k.s.page==Page::Live);
        k.frame[0].sample.touch={true,true,40,30}; // First contact, GamePad tab.
        k.step();
        CHECK(k.s.page==Page::Live);
        k.frame[0].sample.touch={true,true,310,30}; // Slide: not a new contact.
        k.step();
        CHECK(k.s.page==Page::Live);
        k.frame[0].sample.touch={};
        k.step();
        k.frame[0].sample.touch={true,true,310,30}; // New contact on channel 2.
        CHECK(k.step()==Action::None);
        CHECK(k.s.page==Page::Menu && k.s.source==2 && k.s.focus==0);
        k.step();
        CHECK(k.s.page==Page::Menu);
        k.press(B,0);
        CHECK(k.s.page==Page::Live && k.monitor.locked && k.monitor.selected==2);
        k.tap(310,30);
        CHECK(k.s.page==Page::Menu && k.s.source==2 && k.s.focus==0);
    }

    // MotionPlus tab: direct entry requests once; A ignored while requesting;
    // confirmed A sets reference; failure retries without leaving the tab;
    // GamePad A/X and Remote 1 work; tabs reset and release the sensor.
    {
        Fixture p;
        p.openRemote(1,Kind::Remote,0);
        p.choose(2);
        CHECK(p.s.motionTab==MotionTab::Tilt && !p.s.mplusRequested);
        CHECK(p.press(Left,1)==Action::StartMotion);
        CHECK(p.s.motionTab==MotionTab::MotionPlus && p.s.mplusRequested);
        CHECK(p.step()==Action::None); // A held key never requests twice.
        p.sensors[1].mplsPhase=MotionSensorPhase::Requested;
        CHECK(p.press(A,1)==Action::None); // Ignored during the request.
        CHECK(p.press(A,0)==Action::None);
        p.sensors[1].mplsPhase=MotionSensorPhase::Confirmed;
        CHECK(p.press(A,1)==Action::None);
        CHECK(p.press(A,0)==Action::None);
        // Details on MotionPlus: remote 1 or GamePad X, A ignored.
        CHECK(p.press(One,1)==Action::None && p.s.details);
        CHECK(p.press(A,1)==Action::None);
        CHECK(p.press(A,0)==Action::None);
        CHECK(p.press(One,1)==Action::None && !p.s.details);
        CHECK(p.press(X,0)==Action::None && p.s.details);
        CHECK(p.press(X,0)==Action::None && !p.s.details);
        // Tab change from Details closes it and resets the test.
        p.press(One,1);
        CHECK(p.s.details);
        CHECK(p.press(Right,1)==Action::Stop && p.s.motionTab==MotionTab::Tilt);
        CHECK(!p.s.details && !p.s.mplusRequested);
        // Re-enter by left wrap: one explicit request again.
        CHECK(p.press(Left,1)==Action::StartMotion &&
              p.s.motionTab==MotionTab::MotionPlus && p.s.mplusRequested);
        CHECK(p.step()==Action::None);
        // Failure: A, GamePad A and touch action retry on the same tab.
        p.sensors[1].mplsPhase=MotionSensorPhase::Failed;
        CHECK(p.press(A,1)==Action::StartMotion);
        CHECK(p.s.page==Page::Motion && p.s.motionTab==MotionTab::MotionPlus);
        p.sensors[1].mplsPhase=MotionSensorPhase::Failed;
        CHECK(p.press(A,0)==Action::StartMotion);
        CHECK(p.s.motionTab==MotionTab::MotionPlus);
        p.sensors[1].mplsPhase=MotionSensorPhase::Failed;
        CHECK(p.tap(650,445)==Action::StartMotion);
        CHECK(p.s.motionTab==MotionTab::MotionPlus && p.s.mplusRequested);
        // Leaving to Point releases MotionPlus and requests IR; returning
        // from Point to MotionPlus requests MotionPlus once via the arbiter.
        p.sensors[1].mplsPhase=MotionSensorPhase::Idle;
        CHECK(p.press(Left,1)==Action::StartIR &&
              p.s.motionTab==MotionTab::Point);
        CHECK(p.press(Right,1)==Action::StartMotion &&
              p.s.motionTab==MotionTab::MotionPlus);
        CHECK(p.step()==Action::None);
        // B with the GamePad from Details returns to Tests on cell 5.
        p.sensors[1].mplsPhase=MotionSensorPhase::Confirmed;
        p.press(One,1);
        CHECK(p.s.details);
        CHECK(p.press(B,0)==Action::Stop && p.s.page==Page::Menu && p.s.focus==5);
        // Menu cell 5 (Gyroscope) opens and requests directly by touch.
        p.s.focus=5;
        CHECK(p.tap(menuX+menuStepX,menuY+menuStepY*2)==Action::StartMotion);
        CHECK(p.s.page==Page::Motion && p.s.motionTab==MotionTab::MotionPlus);
        CHECK(p.s.mplusRequested);
    }

    // Extension mode transitions are tolerated on all tabs and after return
    // to Tests; a real accessory change remains a loss and clears results.
    {
        Fixture e;
        e.openRemote(1,Kind::Classic,2);
        e.choose(2);
        CHECK(e.s.page==Page::Motion && e.s.motionTab==MotionTab::Tilt);
        e.sensors[1].modeTransition=true;
        e.frame[1].sample.extension=7;
        CHECK(e.step()==Action::None && e.s.page==Page::Motion);
        CHECK(e.s.source==1);
        e.frame[1].sample.extension=2;
        CHECK(e.step()==Action::None && e.s.page==Page::Motion);
        e.frame[1].sample.kind=Kind::Nunchuk;
        CHECK(e.step()==Action::Stop && e.s.page==Page::Live);
        e.openRemote(1,Kind::Classic,2);
        e.sensors[1].modeTransition=true;
        e.frame[1].sample.extension=7;
        CHECK(e.step()==Action::None && e.s.page==Page::Menu && e.s.source==1);
        e.frame[1].sample.kind=Kind::Nunchuk;
        CHECK(e.step()==Action::Stop && e.s.page==Page::Live);
    }

    // Hidden sub-state and helper values default cleanly.
    Fixture z;
    z.openRemote(1,Kind::Remote,0);
    CHECK(z.choose(3)==Action::StartIR);
    CHECK(z.s.page==Page::Motion && z.s.motionTab==MotionTab::Point);
    z.frame[1].sample.buttons=B;
    CHECK(z.step()==Action::Stop && z.s.page==Page::Menu);
    z.s.reset();
    CHECK(z.s.motionTab==MotionTab::Tilt && !z.s.details && !z.s.mplusRequested);

    // Cell 4 switches from LCD (GamePad only) to Connection for
    // Wiimote families, with one shared resolution and availability.
    CHECK(menuPage(4,Kind::GamePad)==Page::LcdIntro);
    CHECK(menuPage(4,Kind::Remote)==Page::Connection);
    CHECK(menuPage(4,Kind::Nunchuk)==Page::Connection);
    CHECK(menuPage(4,Kind::Classic)==Page::Connection);
    CHECK(menuPage(4,Kind::Pro)==Page::LcdIntro);
    {
        Fixture c;
        c.openRemote(1,Kind::Remote,0);
        CHECK(c.s.available(Page::Connection,c.monitor));
        CHECK(c.choose(4)==Action::None && c.s.page==Page::Connection &&
              c.s.source==1);
        // A second Wiimote never makes Connection follow Auto.
        c.frame[2]={Read::Good,{}};
        c.frame[2].sample.kind=Kind::Remote;
        c.frame[2].sample.extension=0;
        c.step();
        CHECK(c.s.page==Page::Connection && c.s.source==1);
        // Losing the Wiimote keeps the page and channel (the tracker outside
        // Session shows the summary).
        c.frame[1]={Read::Lost,{}};
        CHECK(c.step()==Action::None && c.s.page==Page::Connection &&
              c.s.source==1);
        c.step(300);
        CHECK(c.s.page==Page::Connection);
        // Leaving when the source is gone goes to the live card.
        CHECK(c.s.leaveConnection(c.monitor)==Action::None &&
              c.s.page==Page::Live && c.s.source==-1);
        // Reconnect then reopen and leave while available -> Tests.
        Fixture d;
        d.openRemote(2,Kind::Classic,2);
        CHECK(d.choose(4)==Action::None && d.s.page==Page::Connection &&
              d.s.source==2);
        CHECK(d.s.leaveConnection(d.monitor)==Action::None &&
              d.s.page==Page::Menu && d.s.source==2);
        // HOME restore shows Connection without requiring an available pad.
        d.s.reset();
        d.monitor.resume(1000);
        d.s.restoreConnection(2);
        CHECK(d.s.page==Page::Connection && d.s.source==2);
        d.frame[0]={Read::Good,{}};
        d.frame[0].sample.kind=Kind::GamePad;
        CHECK(d.step()==Action::None && d.s.page==Page::Connection);
        // Existing shortcut still exits Connection: to Tests if available.
        d.openRemote(2,Kind::Classic,2);
        CHECK(d.choose(4)==Action::None && d.s.page==Page::Connection);
        d.press(Plus|Minus);
        d.step(999);
        d.step(1);
        d.step(1000);
        CHECK(d.s.page==Page::Menu && d.s.source==2);
    }

    std::printf("Session: tous les tests hôte passent.\n");
    return 0;
}
