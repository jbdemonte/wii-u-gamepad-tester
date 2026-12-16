#include "app.hpp"
#include <cassert>
#include <memory>
using namespace testpad;
using testpad::diag::Page;

struct Rig {
    std::unique_ptr<App> app=std::make_unique<App>();
    Readings r;
    uint64_t now=0;
    Rig() {
        app->start(0);
        r.count=r.counts[0]=r.counts[1]=1;
        r.channels[0].acc={0,-1,0};
        r.channels[1].acc={-.5f,-.866f,0};
        tick(1);
    }
    ~Rig() { app->hardware.shutdown(); }
    void tick(int dt) {
        while(dt>100) { tick(100); dt-=100; }
        ++r.adapter.sequence;
        app->update(now+=dt,r);
    }
    void down(int x,int y,int dt) {
        while(dt>100) { tick(100); dt-=100; }
        r.pad.tpNormal={1,0,x,y}; tick(dt);
    }
    void tap(int x,int y) { down(x,y,260); up(); }
    void cell(int i) { tap(310+290*(i%2),95+68*(i/2)); }
    void up() { r.pad.tpNormal={}; tick(1); }
};
static void history() {
    Rig v;
    auto& a=*v.app;
    auto& s=a.session;
    v.tap(184,36);
    v.cell(4);
    assert(a.connection.monitoring() && a.measured==1);
    auto original=s.generation[1];
    v.r.errors[0]=-9;
    v.tick(20);
    assert(s.generation[1]!=original && !a.monitor.pads[1].supported());
    // Another Wiimote, now with a Nunchuk, takes the same channel.
    v.r.errors[0]=0;
    v.r.channels[0].extensionType=1;
    v.tick(20);
    assert(a.monitor.pads[1].kind==Kind::Nunchuk && a.connection.monitoring());
    assert(a.measured==1 && a.measuredGeneration==original);
    v.tap(310,440);
    assert(a.connection.summaryShown() && !s.done[1]);
    v.tap(70,440);
    v.cell(6);
    v.tap(720,440);
    assert(a.effectSource==1);
    v.r.pad.hold=0x4000;
    v.tick(16);
    v.r.pad.hold=0;
    v.tick(1500);
    assert(s.page==Page::Menu && !s.done[1]);
    auto& adapter=v.r.adapter;
    adapter.available=adapter.hasReport=true;
    adapter.status=GameCubeAdapterStatus::Ready;
    auto& bytes=adapter.report;
    bytes[0]=0x21;
    for(int offset:{1,10}) {
        bytes[offset]=0x14;
        for(int i=3;i<=6;i++) bytes[offset+i]=128;
    }
    for(int i=0;i<2;i++) {
        v.cell(8);
        v.tap(120+409*i,95);
        assert(s.source==5+i);
        v.cell(1);
        v.tap(720,440);
        for(int n=0;n<270;n++) v.tick(16);
        assert(s.done[5+i]==2);
        v.tap(70,440);
    }
    bytes[1]=0;
    v.tick(16);
    assert(!s.done[5] && s.done[6]==2);
    a.suspend(v.now);
    assert(!s.done[6]);
}
static void contexts() {
    enum Change { Details, Close, Summary, Confirm, Cancel, Leave, Restore, StartLcd, Grid, Resume };
    for(int elapsed:{249,250,251}) for(auto change:{Details,Close,Summary,Confirm,Cancel,Leave,Restore,StartLcd,Grid,Resume}) {
        Rig v;
        auto& a=*v.app;
        auto& s=a.session;
        if(change<=Close) {
            v.tap(184,36);
            v.cell(2);
            v.tap(310,440);
            if(change==Close) v.tap(310,440);
            assert(s.page==Page::Motion && s.details==(change==Details));
        } else if(change<=Restore) {
            v.tap(184,36);
            v.cell(4);
            assert(s.page==Page::Connection);
            if(change==Restore) {
                a.suspend(v.now);
                a.resume(v.now+=100);
                v.up();
                assert(a.connection.summaryShown() && !s.done[1]);
            } else if(change==Leave) {
                v.tap(80,440);
                assert(s.page==Page::Menu && !s.done[1]);
            } else {
                v.tap(310,440);
                assert(a.connection.summaryShown() && (s.done[1]&16));
                if(change!=Summary) v.tap(720,440);
                if(change==Cancel) v.tap(310,440);
                assert(a.connection.confirmPending()==(change==Confirm));
            }
        } else {
            v.tap(750,435);
            assert(s.source==0);
            if(change==StartLcd) {
                v.cell(4);
                v.tap(720,440);
                assert(s.page==Page::Lcd);
            } else {
                v.cell(5);
                if(change==Resume) {
                    v.r.pad.hold=0x4000;
                    v.tick(16);
                    v.r.pad.hold=0;
                    assert(s.page==Page::Summary);
                    v.tap(310,440);
                }
                assert(s.page==Page::Touch);
            }
        }
        assert(s.contact.until==v.now+249);
        v.down(250,360,elapsed-1);
        assert(s.contact.current.down==(elapsed>=250));
        v.tick(100);
        assert(s.contact.current.down==(elapsed>=250));
    }
}
// Switching MotionPlus on or off makes the remote reconnect its accessory: for
// a moment the SDK reports no accessory, an unknown one or no sample at all. A
// video from the console shows the whole remote absent for up to half a second,
// several times within a second and a half.
struct Switch : Rig {
    App& a=*app;
    diag::Session& s=a.session;
    KPADStatus& k=r.channels[0];
    explicit Switch(int accessory) {
        fake::gMplsActive[0]=false;
        fake::gMplsMode[0]=-1;
        fake::gSpeakerEnabled[0]=false;
        fake::gEnableMplsCalls[0]=fake::gDisableMplsCalls[0]=0;
        k.mplus.dir.x.x=k.mplus.dir.y.y=k.mplus.dir.z.z=1;
        k.extensionType=accessory;
        tick(16);
        tap(184,36);
    }
    void gyroscope() {
        cell(5);
        assert(s.page==Page::Motion && s.motionTab==diag::MotionTab::MotionPlus);
    }
    void confirm(int accessory) {
        fake::gMplsActive[0]=true;
        k.extensionType=accessory+5;
        tick(16); tick(16);
        assert(a.hardware.motionPlus(1).phase==SensorPhase::Confirmed && s.gyro.valid);
    }
    void error(int status,int ms) { k.error=status; tick(ms); k.error=0; }
    void silence(int code,int ms) {
        r.counts[0]=0; r.errors[0]=code; tick(ms);
        r.counts[0]=1; r.errors[0]=0;
    }
    void reconnect(int last) {
        error(-1,330);
        for(int extension:{0,253,5,255}) { k.extensionType=extension; tick(90); }
        error(-4,60);
        silence(-2,400);
        silence(-1,300);
        k.extensionType=last;
    }
    void press(unsigned bits) { r.pad.hold=bits; tick(16); r.pad.hold=0; tick(1); }
};
static void motionPlusSwitch() {
    for(int accessory:{0,1,2}) {
        Switch v(accessory);
        auto& s=v.s;
        s.done[1]=1;
        const auto generation=s.generation[1];
        v.gyroscope();
        assert(fake::gEnableMplsCalls[0]==1);
        v.reconnect(accessory+5);
        assert(s.page==Page::Motion && s.source==1);
        v.confirm(accessory);
        assert(fake::gEnableMplsCalls[0]==1 && fake::gDisableMplsCalls[0]==0);
        // A late absence that starts just before the end of the settling time.
        v.tick(1800);
        v.error(-1,500);
        v.tick(16);
        assert(s.page==Page::Motion && s.gyro.valid);
        v.tick(2500);
        v.press(0x4000);
        assert(s.page==Page::Menu && fake::gDisableMplsCalls[0]==1);
        fake::gMplsActive[0]=false;
        v.reconnect(accessory);
        assert(s.page==Page::Menu && s.source==1);
        v.tick(100);
        assert(s.page==Page::Menu && s.done[1]==1 && s.generation[1]==generation);
        assert(!v.a.hardware.sensorRestoring(1));
        // Outside a switch, any loss still leaves the tests at once.
        v.tick(2500);
        assert(!v.a.hardware.motionPlusSwitching(1));
        if(accessory==2) v.error(-1,16);
        else { v.k.extensionType=accessory?0:1; v.tick(16); }
        assert(s.page==Page::Live);
    }
    // The mode was already on: nothing to enable, same protection.
    {
        Switch v(1);
        fake::gMplsActive[0]=true;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_NUNCHUK;
        v.gyroscope();
        assert(fake::gEnableMplsCalls[0]==0);
        v.reconnect(6);
        assert(v.s.page==Page::Motion);
        v.confirm(1);
    }
    // Nothing is kept beyond three seconds without an accepted reading.
    enum Loss { Off, Channel, Silent, Removed };
    for(auto loss:{Off,Channel,Silent,Removed}) {
        Switch v(1);
        v.gyroscope();
        if(loss==Off) v.k.error=-1;
        if(loss==Channel) { v.r.counts[0]=0; v.r.errors[0]=-2; }
        if(loss==Silent) { v.r.counts[0]=0; v.r.errors[0]=-1; }
        if(loss==Removed) v.k.extensionType=0;
        v.tick(2800);
        assert(v.s.page==Page::Motion && v.a.monitor.pads[1].kind==Kind::Nunchuk);
        v.tick(300);
        assert(v.s.page==Page::Live);
        assert(v.a.monitor.pads[1].kind==(loss==Removed?Kind::Remote:Kind::Offline));
        // Monitor and Hardware forget it on the same frame.
        assert(v.a.hardware.pad(1).valid==(loss==Removed) && !v.a.hardware.motionPlusSwitching(1));
    }
    // A new attempt during the silence does not extend it.
    {
        Switch v(1);
        v.gyroscope();
        v.tick(5200);
        assert(v.a.hardware.motionPlus(1).phase==SensorPhase::Failed && fake::gEnableMplsCalls[0]==1);
        v.r.counts[0]=0;
        v.r.errors[0]=-1;
        v.tick(1000);
        v.press(0x8000);
        assert(fake::gEnableMplsCalls[0]==2 && v.s.page==Page::Motion);
        v.tick(1700);
        assert(v.s.page==Page::Motion);
        v.tick(400);
        assert(v.s.page==Page::Live && !v.a.hardware.pad(1).valid);
    }
    // An absence that outlasts the settling time may end on the other mode.
    {
        Switch v(1);
        v.gyroscope();
        v.confirm(1);
        v.press(0x4000);
        fake::gMplsActive[0]=false;
        v.k.extensionType=1;
        v.tick(16); v.tick(16);
        assert(!v.a.hardware.sensorRestoring(1));
        v.tick(1800);
        v.error(-1,500);
        v.k.extensionType=6;
        v.tick(16);
        assert(v.s.page==Page::Menu && v.s.source==1);
    }
    // A refused restart never forgets a sound that is still on.
    {
        Switch v(1);
        v.gyroscope();
        v.confirm(1);
        v.press(0x4000);
        fake::gMplsActive[0]=false;
        v.k.extensionType=1;
        v.tick(16);
        v.cell(7);
        v.press(0x8000);
        assert(v.a.hardware.speaker(1).phase==SpeakerPhase::Starting);
        v.k.error=-1;
        v.tick(300);
        assert(!v.a.hardware.startSpeaker(1,v.now));
        assert(v.a.hardware.speaker(1).phase==SpeakerPhase::Starting);
        v.k.error=0;
        for(int i=0;i<200 && v.a.hardware.speaker(1).phase!=SpeakerPhase::Done;i++) {
            fake::fireSpeaker(0,WPADError(0));
            v.tick(20);
        }
        assert(v.a.hardware.speaker(1).phase==SpeakerPhase::Done && !fake::gSpeakerEnabled[0]);
    }
    // No MotionPlus at all: the page stays and offers to try again.
    {
        Switch v(1);
        v.gyroscope();
        v.tick(12000);
        assert(v.s.page==Page::Motion && !v.s.gyro.valid);
        assert(v.a.hardware.motionPlus(1).phase==SensorPhase::Failed);
    }
    // No effect starts on a controller that has not answered for a while.
    for(int cell:{6,7}) {
        Switch v(1);
        v.gyroscope();
        v.confirm(1);
        v.press(0x4000);
        v.k.error=-1;
        v.tick(300);
        v.cell(cell);
        assert(v.s.page==(cell==6?Page::Rumble:Page::Speaker));
        v.press(0x8000);
        assert(v.a.effectSource<0 && !v.a.hardware.vibrationActive(1));
        v.k.error=0;
        fake::gMplsActive[0]=false;
        v.k.extensionType=1;
        v.tick(16);
        v.press(0x8000);
        assert(v.a.effectSource==1);
    }
    // HOME during the settling time: the remote is accepted as soon as it is back.
    {
        Switch v(1);
        v.gyroscope();
        v.confirm(1);
        v.a.suspend(v.now);
        v.a.resume(v.now+=50);
        fake::gMplsActive[0]=false;
        v.k.extensionType=1;
        v.tick(16);
        assert(v.a.monitor.pads[1].kind==Kind::Nunchuk);
    }
}
int main() {
    contexts();
    history();
    motionPlusSwitch();
    for(int elapsed:{249,250,251}) for(int x:{184,786}) {
        Rig v;
        auto& app=*v.app;
        auto& s=app.session;
        v.down(184,36,16);
        assert(s.page==Page::Menu && s.source==1);
        v.up();
        v.down(81,440,260);
        assert(s.page==Page::Live && app.monitor.locked);
        v.up();
        v.down(x,36,elapsed-1);
        assert((s.page==Page::Menu)==(elapsed>=250 && x==184));
        assert(app.monitor.locked==(elapsed<250 || x==184));
        v.tick(350);
        assert((s.page==Page::Menu)==(elapsed>=250 && x==184));
    }
    Rig v;
    auto& a=*v.app;
    auto& s=a.session;
    v.down(750,35,16);
    assert(a.monitor.locked);
    v.up(); v.down(750,35,16);
    assert(!a.monitor.locked);
    v.up(); v.down(310,35,16);
    assert(s.page==Page::Menu && s.source==2 && s.remotePose.roll>29);
    v.up(); v.down(705,438,180);
    assert(s.page==Page::Menu);
    v.r.pad.hold=0x8000;
    v.tick(1);
    assert(s.page==Page::Buttons);
    v.up();
    v.r.pad.hold=0;
    v.r.channels[1].hold=0x1f1f;
    v.tick(16);
    v.r.channels[1].hold=0;
    v.tick(16);
    assert(s.buttonCount()==10 && s.done[2]==1 && !s.done[1]);
    v.down(700,435,260);
    assert(!s.buttonCount() && s.done[2]==1);
    v.up(); v.down(90,435,260);
    v.up(); v.down(90,435,260);
    v.up(); v.down(180,35,260);
    assert(s.source==1 && s.remotePose.roll==0);
    v.r.errors[1]=-9;
    v.tick(16);
    assert(s.done[2]==0 && s.generation[2]==1);
    a.suspend(v.now);
    assert(!s.remotePose.visible());
}
