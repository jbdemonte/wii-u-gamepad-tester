// Host tests of the portable diagnostics logic: simulated
// gestures, transitions, priorities and thresholds. Single main, no SDK.
#include "diagnostics/diagnostics.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
using namespace testpad;
using namespace testpad::diag;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)
// Named invalidFloat instead of nan: the C library declares ::nan too.
constexpr float invalidFloat=std::numeric_limits<float>::quiet_NaN();

// Builds one 37 byte GameCube report; block p starts at offset 1+9p.
static void block(std::array<uint8_t,gcReportLen>& r,int p,uint8_t status,
                  uint8_t b1,uint8_t b2,uint8_t x,uint8_t y,uint8_t cx,
                  uint8_t cy,uint8_t l,uint8_t rr) {
    uint8_t* o=r.data()+1+9*p;
    *o++=status; *o++=b1; *o++=b2; *o++=x; *o++=y; *o++=cx; *o++=cy; *o++=l; *o++=rr;
}
static bool samePorts(const std::array<GcPort,gcPorts>& a, const std::array<GcPort,gcPorts>& b) {
    for(int i=0;i<gcPorts;i++)
        if(a[i].present!=b[i].present || a[i].wired!=b[i].wired ||
           a[i].wavebird!=b[i].wavebird || a[i].motor!=b[i].motor ||
           a[i].buttons!=b[i].buttons || a[i].valid!=b[i].valid || a[i].analog!=b[i].analog)
            return false;
    return true;
}

static void testCountdown() {
    Countdown c(1000);
    CHECK(!c.active() && c.remaining(0)==1000 && !c.due(999999));
    c.begin(500);
    CHECK(c.active() && c.remaining(500)==1000 && c.remaining(1499)==1 && c.remaining(1500)==0);
    CHECK(!c.due(1499));
    CHECK(c.due(1500));           // Fires exactly at the duration, once.
    CHECK(!c.active() && !c.due(2000));
    c.begin(0);
    c.cancel();
    CHECK(!c.active() && !c.due(10000)); // Cancelled never fires.
    Countdown z(0);
    z.begin(7);
    CHECK(z.due(7));              // Zero duration fires at once.
}

static void testHold() {
    Hold hold(Plus|Minus, shortcutMs);
    CHECK(!hold.feed(Plus,0));
    CHECK(!hold.feed(Plus|Minus,100));
    CHECK(!hold.feed(Plus,200));  // A release cancels and restarts from zero.
    CHECK(!hold.feed(Plus|Minus,300));
    CHECK(!hold.feed(Plus|Minus,1299));
    CHECK(hold.feed(Plus|Minus,1300)); // One second after 300.
    CHECK(!hold.feed(Plus|Minus,1400)); // Latched while still held.
    CHECK(!hold.feed(0,1500));
    CHECK(!hold.feed(Plus|Minus,1600)); // Re-arms after release.
    CHECK(hold.feed(Plus|Minus,2600));
    // GameCube Start held one second, shorter cycles do not fire.
    Hold start(Plus, gcMenuMs);
    CHECK(!start.feed(Plus,0));
    CHECK(!start.feed(Plus,999));
    CHECK(!start.feed(0,1000));   // Released before the delay: measurable cycle.
    CHECK(!start.feed(Plus,1001));
    CHECK(start.feed(Plus,2001));
}

static void testButtonTracker() {
    ButtonTracker t;
    t.update(A);                  // Held at opening: the cycle is only armed.
    CHECK(t.countOf(A)==0 && t.total()==0);
    t.update(A);                  // Still held: still no count.
    CHECK(t.countOf(A)==0);
    t.update(0);
    CHECK(t.total()==0);
    t.update(A|B);
    CHECK(t.total()==0);
    t.update(A);
    CHECK(t.countOf(A)==0 && t.countOf(B)==1);
    t.update(LS|RS);
    CHECK(t.countOf(A)==1 && t.total()==2);
    t.update(0x80000000u);
    t.update(0);
    CHECK(t.countOf(LS)==1 && t.countOf(RS)==1 && t.total()==4);
    // Separate trackers keep Wiimote and extension independent.
    ButtonTracker w, e;
    w.update(0);
    w.update(A|B);
    e.update(0);
    e.update(C);
    CHECK(w.countOf(C)==0 && e.countOf(A)==0 && e.countOf(B)==0);
    w.update(0);
    e.update(0);
    CHECK(w.total()==2 && e.total()==1);   // Counted at the release.
    t.reset();
    CHECK(t.total()==0 && t.countOf(A)==0);
    t.update(A);                  // Held at the new opening: no count.
    CHECK(t.countOf(A)==0);
    t.update(0);
    CHECK(t.countOf(A)==0);
}

static void testStickStats() {
    StickStats st;
    float x0=0,x1=0,y0=0,y1=0;
    CHECK(!st.extremes(x0,x1,y0,y1));
    st.update({0.1f,-0.2f},1000);
    st.update({0.5f,0.5f},1500);
    st.update({-1.f,0.f},1600);
    CHECK(st.extremes(x0,x1,y0,y1));
    CHECK(x0==-1.f && x1==0.5f && y0==-0.2f && y1==0.5f);
    CHECK(st.maxRadius()==1.f);   // No correction: raw extremes and radius.
    CHECK(st.position.x==-1.f && st.position.y==0.f);
    st.update({invalidFloat,0},1700); // Non-finite discarded, position kept.
    st.update({0,invalidFloat},1701);
    CHECK(st.position.x==-1.f);
    std::vector<Stick> tr;
    st.tracePoints(1701,tr);
    CHECK(tr.size()==3 && tr[0].x==0.1f && tr[1].x==0.5f && tr[2].x==-1.f);
    st.update({4.f,0},3601);      // Everything before 1601 expires: 2001 ms old.
    st.tracePoints(3601,tr);
    CHECK(tr.size()==1 && tr[0].x==4.f);
    // Bounded buffer: 150 pushes at 60 Hz keep the last 128 points.
    StickStats big;
    for(int i=0;i<150;i++) big.update({float(i),0},10000+i*10);
    big.tracePoints(11490,tr);
    CHECK(tr.size()==128 && tr.front().x==22.f && tr.back().x==149.f);
    CHECK(big.maxRadius()==149.f);
    big.reset();
    CHECK(!big.extremes(x0,x1,y0,y1) && big.maxRadius()==0);
    std::vector<Stick> empty;
    big.tracePoints(0,empty);
    CHECK(empty.empty());
}

static void testStickRest() {
    StickStats st;
    CHECK(st.phase()==RestPhase::Idle);
    st.startRest(1000);
    CHECK(st.phase()==RestPhase::Release);
    CHECK(!st.due(1999));
    CHECK(st.due(2000));          // One second to release the controller.
    CHECK(st.phase()==RestPhase::Measuring);
    st.update({0.2f,0.f},2100);
    st.update({0.4f,0.f},2200);
    st.update({invalidFloat,0},2300); // Discarded and flagged as interrupted.
    CHECK(st.interruptedFlag());
    st.update({0.6f,0.f},2400);
    CHECK(!st.due(4999));
    CHECK(st.due(5000));          // Measuring runs 2000 to 5000, not to 5400.
    CHECK(st.phase()==RestPhase::Done);
    CHECK(st.interruptedFlag());
    float x=0,y=0;
    CHECK(!st.restAverage(x,y)); // Interrupted measurements cannot certify rest.
    CHECK(!st.due(99999));        // No re-fire.
    st.reset();
    CHECK(st.phase()==RestPhase::Idle && !st.interruptedFlag());
    // An interrupted measurement without a single valid sample delivers none.
    st.startRest(0);
    CHECK(st.due(1000));
    st.update({invalidFloat,0},1100);
    CHECK(st.due(4000));
    CHECK(!st.restAverage(x,y));  // No valid sample: no result.
    st.reset();
    st.startRest(0);
    st.update({0.1f,0.1f},500);   // Samples before measuring do not count.
    CHECK(st.due(1000));
    st.update({0.3f,0.4f},1100);
    CHECK(st.due(4000));
    CHECK(st.restAverage(x,y) && std::fabs(x-0.3f)<1e-6f && std::fabs(y-0.4f)<1e-6f);
    CHECK(st.restRadius()==0.5f);
    CHECK(!st.interruptedFlag());
}

static void testTrigger() {
    TriggerStats l, r;
    float lo=0,hi=0;
    CHECK(!l.range(lo,hi));
    l.update(0.f);
    l.update(1.f);
    CHECK(l.range(lo,hi) && lo==0.f && hi==1.f && !l.isAnalog());
    r.update(0.25f);
    r.update(invalidFloat);       // Discarded.
    r.update(0.75f);
    CHECK(r.range(lo,hi) && lo==0.25f && hi==0.75f && r.isAnalog());
    r.reset();
    CHECK(!r.range(lo,hi) && !r.isAnalog());
}

static void testLcd() {
    Lcd lcd;
    CHECK(!lcd.running);
    lcd.begin(0);
    CHECK(lcd.running && lcd.color==LcdColor::Black);
    // A touch shorter than 800 ms advances on its release.
    CHECK(lcd.touch(true,true,10)==LcdAction::None);
    CHECK(lcd.touch(true,true,200)==LcdAction::None);
    CHECK(lcd.touch(false,true,300)==LcdAction::Advance);
    CHECK(lcd.color==LcdColor::White);
    // A release needs no valid flag; an invalid contact is cancelled.
    CHECK(lcd.touch(true,true,400)==LcdAction::None);
    CHECK(lcd.touch(false,true,500)==LcdAction::Advance);
    CHECK(lcd.color==LcdColor::Red);
    CHECK(lcd.touch(true,false,600)==LcdAction::None); // Invalid contact cancelled.
    CHECK(lcd.touch(false,true,700)==LcdAction::None); // Its release does nothing.
    CHECK(lcd.color==LcdColor::Red);
    // A advances on its press edge only, released before each new press.
    CHECK(lcd.button(A,800)==LcdAction::Advance);      // Red to Green.
    CHECK(lcd.button(A,900)==LcdAction::None);
    CHECK(lcd.button(0,1000)==LcdAction::None);
    CHECK(lcd.button(A,1100)==LcdAction::Advance);     // Green to Blue.
    CHECK(lcd.button(0,1200)==LcdAction::None);
    CHECK(lcd.button(A,1300)==LcdAction::Advance);     // Blue to Gray.
    CHECK(lcd.button(0,1400)==LcdAction::None);
    CHECK(lcd.color==LcdColor::Gray);
    CHECK(lcd.button(A,1500)==LcdAction::Wrap);        // The last colour: back to the menu.
    CHECK(!lcd.running);
    // B exits at once.
    lcd.begin(2000);
    CHECK(lcd.color==LcdColor::Black);
    CHECK(lcd.button(B,2100)==LcdAction::Exit);
    CHECK(!lcd.running);
    // A touch held 800 ms exits on its release, without advancing.
    lcd.begin(3000);
    CHECK(lcd.touch(true,true,3100)==LcdAction::None);
    CHECK(lcd.touch(true,true,3899)==LcdAction::None);
    CHECK(lcd.touch(true,true,3900)==LcdAction::Exit);
    CHECK(lcd.touch(false,true,3901)==LcdAction::None);
    CHECK(!lcd.running && lcd.color==LcdColor::Black);
    // 30 s without action auto exit, priority to the output even while a touch is held.
    lcd.begin(0);
    CHECK(lcd.touch(true,true,100)==LcdAction::None);
    CHECK(lcd.touch(true,true,30000)==LcdAction::Exit);
    CHECK(!lcd.running);
    // Every action rearms the 30 s timer: 29.95 s after the advance at 200,
    // the screen is still alive and a new advance works.
    lcd.begin(0);
    CHECK(lcd.touch(true,true,100)==LcdAction::None);
    CHECK(lcd.touch(false,true,200)==LcdAction::Advance);   // Rearms at 200.
    CHECK(lcd.touch(true,true,30100)==LcdAction::None);
    CHECK(lcd.touch(false,true,30150)==LcdAction::Advance); // 29.95 s: still running.
    CHECK(lcd.color==LcdColor::Red);
    // cancelTouch forgets a held contact; its release does nothing.
    lcd.begin(0);
    CHECK(lcd.touch(true,true,100)==LcdAction::None);
    lcd.cancelTouch();
    CHECK(lcd.touch(false,true,200)==LcdAction::None);
    CHECK(lcd.color==LcdColor::Black);
    CHECK(lcd.touch(true,true,300)==LcdAction::None);
    CHECK(lcd.touch(false,true,400)==LcdAction::Advance);
    CHECK(lcd.color==LcdColor::White);
    // Nothing happens once the screen is closed.
    lcd.begin(0);
    CHECK(lcd.button(B,10)==LcdAction::Exit);
    CHECK(lcd.touch(true,true,20)==LcdAction::None);
    CHECK(lcd.button(A,30)==LcdAction::None);
}

static void testTouchGrid() {
    TouchGrid g;
    CHECK(g.column(0)==0 && g.column(853)==15 && g.row(0)==0 && g.row(479)==8);
    g.begin();
    CHECK(g.isActive() && g.total()==0);
    // Corners and edges check their cell, no interpolation between samples.
    CHECK(!g.update({true,true,0,0},0));
    CHECK(g.cell(0,0) && g.total()==1);
    CHECK(!g.update({true,true,853,479},10));
    CHECK(g.cell(15,8) && g.total()==2);
    CHECK(!g.cell(7,4));          // Skipped cell stays unchecked.
    // Moving inside the 8 pixel radius keeps the session and the cells.
    CHECK(!g.update({true,true,5,3},20));
    CHECK(g.total()==2);
    CHECK(g.exiting(20));
    // Out of the radius: the still hold restarts, the checked cells stay.
    CHECK(!g.update({true,true,20,20},30));
    CHECK(g.total()==2 && g.cell(0,0) && g.cell(15,8));
    CHECK(g.exiting(30) && g.remaining(30)==stillMs);
    // Invalid or lost contact: the cells stay, the still hold stops.
    CHECK(!g.update({true,false,20,20},40));
    CHECK(g.total()==2 && !g.exiting(40));
    CHECK(!g.update({true,true,100,100},50));
    CHECK(g.total()==3 && g.exiting(50));
    CHECK(!g.update({false,true,100,100},60));
    CHECK(g.total()==3 && !g.exiting(60));
    // Out of screen too: cells stay, the still hold stops.
    CHECK(!g.update({true,true,400,240},70));
    CHECK(!g.update({true,true,900,240},80));
    CHECK(g.total()==4 && !g.exiting(80));
    g.begin();                    // Only begin() clears the grid.
    CHECK(g.total()==0);
    // Still hold of two seconds fires once; only a move beyond 8 pixels or an
    // invalid contact resets the countdown.
    CHECK(!g.update({true,true,400,240},1000));
    CHECK(g.exiting(1000) && g.remaining(1000)==stillMs && g.remaining(2500)==stillMs-1500);
    CHECK(!g.update({true,true,402,241},1500)); // Small move: countdown untouched.
    CHECK(!g.update({true,true,401,240},1600));
    CHECK(!g.update({true,true,400,240},2999));
    CHECK(g.update({true,true,400,240},3000));  // Fires exactly 2000 ms after 1000.
    CHECK(!g.exiting(3000));
    CHECK(!g.update({true,true,400,240},3001)); // Never fires twice.
    CHECK(!g.update({true,true,410,240},3100)); // Beyond the 8 pixel radius: reset.
    CHECK(g.exiting(3100) && g.remaining(3100)==stillMs);
    CHECK(!g.update({true,true,410,240},5099));
    CHECK(g.update({true,true,410,240},5100));  // Fires 2000 ms after 3100.
    CHECK(!g.update({true,true,410,240},5101));
    // Trace keeps the valid samples, oldest first, bounded to 128.
    TouchGrid t;
    t.begin();
    for(int i=0;i<150;i++) t.update({true,true,10+i,10},1000+i);
    std::vector<Point> tr;
    t.tracePoints(tr);
    CHECK(tr.size()==128 && tr.front().x==32 && tr.back().x==159); // Last 128 of x=10..159.
}

static void testOrientation() {
    Mat3 id=Mat3::identity();
    CHECK(id.m[0][0]==1 && id.m[1][1]==1 && id.m[2][2]==1 && id.m[0][1]==0);
    Vec3 v=id.transform({1,2,3});
    CHECK(v.x==1 && v.y==2 && v.z==3);
    // Known rotations of ninety degrees around each axis.
    const float h=1.5707963f;
    Mat3 ry=Mat3::identity().rotate(0,h,0);
    Vec3 p=ry.transform({1,0,0});
    CHECK(std::fabs(p.x)<1e-4f && std::fabs(p.z+1)<1e-4f); // x axis goes to -z.
    Mat3 rx=Mat3::identity().rotate(h,0,0);
    Vec3 q=rx.transform({0,1,0});
    CHECK(std::fabs(q.y)<1e-4f && std::fabs(q.z-1)<1e-4f); // y axis goes to +z.
    Mat3 rz=Mat3::identity().rotate(0,0,h);
    Vec3 s=rz.transform({1,0,0});
    CHECK(std::fabs(s.x)<1e-4f && std::fabs(s.y-1)<1e-4f); // x axis goes to +y.
    // Projection: z toward the viewer, y downward, invalid behind the eye.
    ScreenPoint c=project({0,0,0},100);
    CHECK(c.valid && c.x==0 && c.y==0);
    ScreenPoint r=project({1,0,0},100);
    CHECK(r.valid && r.x==100 && r.y==0);
    ScreenPoint d=project({0,1,0},100);
    CHECK(d.valid && d.x==0 && d.y==-100);
    CHECK(!project({0,0,8},100).valid);  // At the eye plane.
    CHECK(!project({0,0,9},100).valid);  // Behind it.
    ScreenPoint near=project({0,0,4},100);
    CHECK(near.valid && near.x==0 && near.y==0);
}

static void testGameCube() {
    std::array<uint8_t,gcReportLen> r{};
    std::array<GcPort,gcPorts> ports{};
    r[0]=gcReportId;
    block(r,0,gcStatusWired|gcStatusMotor,0xFF,0x0F,200,50,128,128,255,0);
    block(r,1,gcStatusWavebird,0x11,0x02,0,0,0,0,0,0);
    block(r,2,0,0,0,0,0,0,0,0,0);          // Port 3 absent.
    CHECK(GcReport::decode(r.data(),gcReportLen,ports));
    CHECK(ports[0].present && ports[0].wired && !ports[0].wavebird && ports[0].motor);
    // 0xFF: A B X Y Left Right Down Up. 0x0F: Start Z R L, mapped to Plus Z R L.
    CHECK(ports[0].buttons==(A|B|X|Y|Left|Right|Down|Up|Plus|Z|R|L));
    CHECK(ports[0].analog[0]==200 && ports[0].analog[1]==50 && ports[0].analog[4]==255);
    CHECK(ports[1].present && ports[1].wavebird && !ports[1].wired && !ports[1].motor);
    CHECK(ports[1].buttons==(A|Left|Z));   // b1 0x11: A and Left; b2 0x02: Z.
    CHECK(!ports[2].present && !ports[2].valid);
    CHECK(!ports[3].present && !ports[3].valid);
    // Byte 1 bits 0 to 7: A B X Y Left Right Down Up; byte 2 bits 0 to 3: Start Z R L.
    r[0]=gcReportId;
    block(r,0,gcStatusWired,0x01,0x01,0,0,0,0,0,0); // A and Start.
    CHECK(GcReport::decode(r.data(),gcReportLen,ports));
    CHECK(ports[0].buttons==(A|Plus));
    block(r,0,gcStatusWired,0x80,0x08,0,0,0,0,0,0); // Up and L.
    CHECK(GcReport::decode(r.data(),gcReportLen,ports));
    CHECK(ports[0].buttons==(Up|L));
    // Bad identifier, null data or a length other than 37: no decoding.
    std::array<GcPort,gcPorts> keep=ports;
    r[0]=0x22;
    CHECK(!GcReport::decode(r.data(),gcReportLen,ports));
    CHECK(!GcReport::decode(nullptr,gcReportLen,ports));
    CHECK(!GcReport::decode(r.data(),36,ports));
    CHECK(samePorts(ports,keep));          // Invalid reports leave the state untouched.
    r[0]=gcReportId;
    std::array<uint8_t,gcReportLen+1> long38{};
    for(int i=0;i<gcReportLen;i++) long38[i]=r[i];
    CHECK(!GcReport::decode(long38.data(),gcReportLen+1,ports));
    CHECK(samePorts(ports,keep));
    // Four ports at once, mixed wired and WaveBird.
    r={};
    r[0]=gcReportId;
    block(r,0,gcStatusWired|gcStatusMotor,0,0,0,0,0,0,0,0);
    block(r,1,gcStatusWavebird,0,0,0,0,0,0,0,0);
    block(r,2,gcStatusWired,0,0,0,0,0,0,0,0);
    block(r,3,gcStatusMotor|gcStatusWavebird,0,0,0,0,0,0,0,0);
    CHECK(GcReport::decode(r.data(),gcReportLen,ports));
    CHECK(ports[0].wired && ports[0].motor && ports[1].wavebird && ports[2].wired &&
          !ports[2].motor && ports[3].wavebird && ports[3].motor && !ports[3].wired);
    // Vibration: exactly five bytes, identifier then one byte per port.
    std::array<bool,gcPorts> all{true,true,true,true};
    auto cmd=GcReport::vibrateCommand(all,ports);
    CHECK(cmd.size()==static_cast<size_t>(gcVibrateLen) && cmd[0]==gcVibrate);
    CHECK(cmd[1]==1 && cmd[2]==0 && cmd[3]==0 && cmd[4]==0); // Port 1 only: wired with motor.
    std::array<bool,gcPorts> none{false,false,false,false};
    auto cmdNone=GcReport::vibrateCommand(none,ports);
    CHECK(cmdNone[0]==gcVibrate);
    for(int i=1;i<gcVibrateLen;i++) CHECK(cmdNone[i]==0);
    std::array<bool,gcPorts> only2{false,false,true,false};
    auto one=GcReport::vibrateCommand(only2,ports); // Wired but without motor power.
    for(int i=1;i<gcVibrateLen;i++) CHECK(one[i]==0);
    auto off=GcReport::stopCommand();
    CHECK(off.size()==static_cast<size_t>(gcVibrateLen) && off[0]==gcVibrate);
    for(int i=1;i<gcVibrateLen;i++) CHECK(off[i]==0);
}

static void testVibration() {
    Vibration v;
    CHECK(!v.isRunning() && !v.due(0));
    v.start(100);
    CHECK(v.isRunning());
    CHECK(!v.due(399));
    CHECK(v.due(400));              // 300 ms pulse expires.
    CHECK(!v.isRunning());
    CHECK(!v.due(401));             // No rearm, no repetition.
    v.start(500);
    v.stop();                       // Explicit interruption.
    CHECK(!v.isRunning() && !v.due(5000));
    v.start(600);
    v.start(700);                   // A new explicit action restarts the pulse.
    CHECK(v.due(1000));
}

static void testSensorGate() {
    SensorGate g;
    CHECK(g.state==SensorState::Idle && !g.attempted);
    g.request(0);
    CHECK(g.state==SensorState::Requested && g.attempted);
    g.request(10);                  // No retry loop on the same connection.
    CHECK(g.state==SensorState::Requested);
    CHECK(!g.due(4999));
    CHECK(g.due(5000));             // Confirmation delay elapsed.
    CHECK(g.state==SensorState::Failed && !g.due(5001));
    g.request(6000);                // Still refused after a failure.
    CHECK(g.state==SensorState::Failed);
    g.cancel();                     // Physical replacement: attempt cancelled.
    CHECK(g.state==SensorState::Idle && !g.attempted);
    g.request(7000);
    g.confirm();
    CHECK(g.state==SensorState::Confirmed && !g.due(99999));
    g.fail();                       // Confirmed stays confirmed.
    CHECK(g.state==SensorState::Confirmed);
    g.reset();
    CHECK(g.state==SensorState::Idle && !g.attempted);
    g.request(0);
    g.fail();
    CHECK(g.state==SensorState::Failed);
}

int main() {
    testCountdown();
    testHold();
    testButtonTracker();
    testStickStats();
    testStickRest();
    testTrigger();
    testLcd();
    testTouchGrid();
    testOrientation();
    testGameCube();
    testVibration();
    testSensorGate();
    std::printf("Diagnostics: tous les tests hôte passent.\n");
    return 0;
}