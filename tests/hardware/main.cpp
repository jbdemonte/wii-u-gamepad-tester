// Host simulated tests of the real hardware layer: short
// scenarios driving src/hardware.cpp against the fake WUT SDK of WUT.hpp.
// Compile (host): c++ -std=c++17 -Wall -Wextra -Itests/hardware -Isrc \
//     src/hardware.cpp tests/hardware/main.cpp -o /tmp/hw-test
#include "hardware.hpp"
#include "WUT.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace testpad;
static_assert(WPAD_SPEAKER_CMD_OFF==0 && WPAD_SPEAKER_CMD_ON==1 &&
              WPAD_SPEAKER_CMD_MUTE==2 && WPAD_SPEAKER_CMD_UNMUTE==3 &&
              WPAD_SPEAKER_CMD_PLAY==4,"fake speaker commands match wpad.h");
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)

static void resetFake() {
    fake::gWorkareaSet=false;
    fake::gMplsWorkSize=64;
    for(int i=0;i<4;i++) {
        fake::gMplsActive[i]=false;
        fake::gMplsMode[i]=-1;
        fake::gEnableMplsCalls[i]=0;
        fake::gDisableMplsCalls[i]=0;
        fake::gMplsIntegrated[i]=-1;
        fake::gDpd[i]=false;
        fake::gEnableDpdCalls[i]=0;
        fake::gDisableDpdCalls[i]=0;
        fake::gBatteryLevel[i]=static_cast<uint8_t>(i);
        fake::gMotorOn[i]=0;
        fake::gMotorCalls[i]=0;
        fake::gSpeakerEnabled[i]=false;
        fake::gSpeakerCalls[i]=0;
        fake::gSpeakerCmd[i]=0;
        fake::gSpeakerControlResult[i]=0;
        fake::gSpeakerHistory[i].clear();
        fake::gSpeakerCb[i]=nullptr;
    }
    fake::gMotorEnabledGlobal=true;
    fake::gCanSendStream=true;
    fake::gSendStreamCalls=0;
    fake::gMaxSentPacket=0;
    fake::gSentBytes=0;
    fake::gStreamError=0;
    fake::gWencFail=false;
    fake::gSentData.clear();
    fake::gGpMotorResult=0;
    fake::gGpMotorCalls=0;
    fake::gGpMotorBits=0;
    fake::gGpMotorStops=0;
    fake::gSetupResult=true;
    fake::gAddClientResult=true;
    fake::gSetupCalls=0;
    fake::gAddClientCalls=0;
    fake::gTeardownCalls=0;
    fake::gDelClientCalls=0;
    fake::gAttachCb=nullptr;
    fake::gClient=nullptr;
    fake::gReads.clear();
    fake::gWrites.clear();
}

static KPADStatus wiimoteStatus() {
    KPADStatus s{};
    s.extensionType=WPAD_EXT_CORE;
    s.acc={1.5f,-2.0f,9.8f};
    return s;
}
static KPADStatus nunchukStatus() {
    KPADStatus s{};
    s.extensionType=WPAD_EXT_NUNCHUK;
    s.nunchuk.acc={0.5f,0.25f,9.6f};
    return s;
}
static KPADStatus mplsStatus() {
    KPADStatus s{};
    s.extensionType=WPAD_EXT_MPLUS;
    s.mplus.vel={1,2,3};
    s.mplus.angles={4,5,6};
    return s;
}
static VPADStatus gamePadStatus(uint8_t battery) {
    VPADStatus s{};
    s.accelerometer.acc={0.1f,0.2f,1.0f};
    s.gyro={0.01f,0.02f,0.03f};
    s.angle={10.f,20.f,30.f};
    s.direction.x={1,0,0};
    s.direction.y={0,1,0};
    s.direction.z={0,0,1};
    s.battery=battery;
    return s;
}
static void attachOfficial() {
    CHECK(fake::gAttachCb!=nullptr);

    HIDDevice d{};
    d.vid=0x7e05; // Wii U byte order of 057e
    d.pid=0x3703;
    d.interfaceIndex=0;
    d.handle=reinterpret_cast<void*>(123);
    fake::gAttachCb(nullptr,&d,HID_DEVICE_ATTACH);
}
static void detachOfficial() {
    CHECK(fake::gAttachCb!=nullptr);

    HIDDevice d{};
    d.vid=0x7e05;
    d.pid=0x3703;
    d.interfaceIndex=0;
    d.handle=reinterpret_cast<void*>(123);
    fake::gAttachCb(nullptr,&d,HID_DEVICE_DETACH);
}
// Drains one GameCube report per tick and completes the matching read.
static void deliverReport(uint8_t portStatus) {
    CHECK(fake::gReads.size()==1);
    fake::PendingRead r=fake::gReads[0];
    CHECK(r.length==37 && r.handle!=0);
    r.buffer[0]=0x21;
    r.buffer[1+9*1]=portStatus; // port 1 motor-capable
    fake::gReads.erase(fake::gReads.begin());
    r.callback(r.handle,0,r.buffer,37,r.context);
}
// Completes every pending write; returns the rumble masks sent (0 = stop).
static std::vector<uint8_t> completeWrites() {
    std::vector<uint8_t> masks;
    while(!fake::gWrites.empty()) {
        fake::PendingWrite w=fake::gWrites.front();
        fake::gWrites.erase(fake::gWrites.begin());
        if(w.length==5 && w.data[0]==0x11) masks.push_back(w.data[1]|(w.data[2]<<1)|(w.data[3]<<2)|(w.data[4]<<3));
        w.callback(w.handle,0,w.data,w.length,w.context);
    }
    return masks;
}

// Unknown battery levels: raw SDK values, 0xff/level>4 means unknown.
static void testBatteryUnknownLevels() {
    resetFake();
    Hardware hw;
    CHECK(hw.init());
    CHECK(hw.motionPlusWorkareaReady());
    fake::gBatteryLevel[0]=0;
    fake::gBatteryLevel[1]=4;
    fake::gBatteryLevel[2]=5;
    fake::gBatteryLevel[3]=0xff;
    hw.captureKPad(1,wiimoteStatus(),0);
    hw.captureKPad(2,nunchukStatus(),0);
    hw.captureKPad(3,wiimoteStatus(),0);
    hw.captureKPad(4,wiimoteStatus(),0);
    auto b0=hw.battery(1);
    CHECK(b0.connected && b0.levelValid && b0.level==0);
    auto b1=hw.battery(2);
    CHECK(b1.levelValid && b1.level==4);
    auto b2=hw.battery(3);
    CHECK(!b2.levelValid && b2.level==5);
    auto b3=hw.battery(4);
    CHECK(!b3.levelValid && b3.level==0xff);
    // GamePad: only 0xff is unknown.
    VPADStatus gp=gamePadStatus(0x7f);
    hw.captureGamePad(gp,0);
    auto g=hw.battery(0);
    CHECK(g.connected && g.levelValid && g.level==0x7f);
    gp.battery=0xff;
    hw.captureGamePad(gp,10);
    CHECK(!hw.battery(0).levelValid);
    // Pro controller exposes the charging flag.
    KPADStatus pro{};
    pro.extensionType=WPAD_EXT_PRO_CONTROLLER;
    pro.pro.charging=1;
    hw.captureKPad(1,pro,20);
    CHECK(hw.battery(1).chargingKnown && hw.battery(1).charging);
    pro.pro.charging=0;
    hw.captureKPad(1,pro,30);
    CHECK(hw.battery(1).chargingKnown && !hw.battery(1).charging);
    // Expiry clears the level after 250 ms.
    hw.tick(300);
    CHECK(!hw.battery(1).connected && !hw.battery(1).levelValid);
    hw.shutdown();
}

static void testSensors() {
    Hardware hw;
    CHECK(hw.init() && hw.motionPlusWorkareaReady());
    auto s=wiimoteStatus();
    hw.captureKPad(1,s,0);
    hw.captureKPad(2,nunchukStatus(),0);
    CHECK(hw.startInfrared(2,0));
    CHECK(hw.infrared(2).phase==SensorPhase::Requested);
    fake::gDpd[1]=true;
    auto n=nunchukStatus();
    n.posValid=1;
    n.pos={.25f,-.5f};
    hw.captureKPad(2,n,10);
    CHECK(hw.pad(2).pointerValid && hw.pad(2).pointer.y==-.5f);
    n.posValid=0;
    hw.captureKPad(2,n,20);
    CHECK(!hw.pad(2).pointerValid);
    hw.stopInfrared(2);
    CHECK(fake::gDisableDpdCalls[1]==1);
    CHECK(hw.startMotionPlus(1,20));
    CHECK(fake::gMplsMode[0]==WPAD_MPLS_MODE_MPLS_ONLY);
    fake::gMplsActive[0]=true;
    hw.captureKPad(1,s,40);
    CHECK(hw.motionPlus(1).phase==SensorPhase::Requested);
    s=mplsStatus();
    hw.captureKPad(1,s,60);
    CHECK(hw.motionPlus(1).phase==SensorPhase::Confirmed);
    CHECK(hw.pad(1).mplusValid && hw.pad(1).mplusVel.z==3);
    hw.stopMotionPlus(1);
    CHECK(fake::gDisableMplsCalls[0]==1);
    CHECK(hw.startMotionPlus(2,60));
    CHECK(fake::gMplsMode[1]==WPAD_MPLS_MODE_MPLS_NUNCHUK);
    CHECK(hw.startInfrared(1,60));
    for(unsigned t=60;t<=5060;t+=100) {
        hw.captureKPad(1,s,t);
        hw.captureKPad(2,n,t);
        hw.tick(t);
    }
    CHECK(hw.motionPlus(2).phase==SensorPhase::Failed);
    CHECK(hw.infrared(1).phase==SensorPhase::Failed);
    CHECK(fake::gEnableDpdCalls[0]==1 && fake::gEnableMplsCalls[1]==1);
    hw.stopMotionPlus(2);
    fake::gMplsActive[1]=true;
    fake::gMplsMode[1]=WPAD_MPLS_MODE_MPLS_ONLY;
    CHECK(hw.startMotionPlus(2,5100));
    CHECK(fake::gMplsMode[1]==WPAD_MPLS_MODE_MPLS_NUNCHUK);
    hw.stopMotionPlus(2);
    CHECK(fake::gMplsMode[1]==WPAD_MPLS_MODE_MPLS_ONLY);
    hw.shutdown();
}

static void testMotionPlusDiagnostics() {
    Hardware hw;
    CHECK(hw.init());
    auto s=wiimoteStatus();
    fake::gMplsIntegrated[0]=1;
    hw.captureKPad(1,s,0);
    CHECK(hw.pad(1).integrated==1);
    fake::gMplsIntegrated[0]=0;
    hw.captureKPad(1,s,10);
    CHECK(hw.pad(1).integrated==0);
    fake::gMplsIntegrated[0]=-1;
    hw.captureKPad(1,s,20);
    CHECK(hw.pad(1).integrated==-1);

    auto classic=wiimoteStatus();
    classic.extensionType=WPAD_EXT_CLASSIC;
    fake::gMplsIntegrated[2]=1;
    hw.captureKPad(3,classic,0);
    CHECK(hw.pad(3).integrated==1);
    CHECK(hw.startMotionPlus(3,0));
    CHECK(hw.motionPlus(3).requestedMode==WPAD_MPLS_MODE_MPLS_CLASSIC);
    CHECK(hw.motionPlus(3).observedMode==WPAD_MPLS_MODE_NONE);
    fake::gMplsActive[2]=true;
    fake::gMplsMode[2]=WPAD_MPLS_MODE_MPLS_CLASSIC;
    auto mpls=mplsStatus();
    mpls.extensionType=WPAD_EXT_MPLUS_CLASSIC;
    hw.captureKPad(3,mpls,10);
    CHECK(hw.motionPlus(3).phase==SensorPhase::Confirmed);
    CHECK(hw.motionPlus(3).observedMode==WPAD_MPLS_MODE_MPLS_CLASSIC);
    hw.stopMotionPlus(3);

    hw.captureKPad(1,s,20);
    CHECK(hw.startMotionPlus(1,20));
    CHECK(hw.motionPlus(1).requestedMode==WPAD_MPLS_MODE_MPLS_ONLY);
    fake::gMplsActive[0]=true;
    fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_NUNCHUK;
    for(unsigned t=30;t<5020;t+=100) {
        hw.captureKPad(1,s,t);
        hw.tick(t);
    }
    hw.captureKPad(1,s,5020);
    hw.tick(5020);
    CHECK(hw.motionPlus(1).phase==SensorPhase::Failed);
    CHECK(hw.motionPlus(1).requestedMode==WPAD_MPLS_MODE_MPLS_ONLY);
    CHECK(hw.motionPlus(1).observedMode==WPAD_MPLS_MODE_MPLS_NUNCHUK);
    CHECK(fake::gDisableMplsCalls[0]==1);
    hw.shutdown();
}

static void testOutputs() {
    Hardware hw;
    CHECK(hw.init());
    auto gp=gamePadStatus(2);
    auto s=wiimoteStatus();
    hw.captureGamePad(gp,0);
    CHECK(hw.startVibration(0,0));
    CHECK(fake::gGpMotorBits==36);
    hw.captureGamePad(gp,200);
    hw.tick(299);
    CHECK(hw.vibrationActive(0));
    hw.tick(300);
    CHECK(!hw.vibrationActive(0) && fake::gGpMotorStops==1);
    hw.captureKPad(1,s,400);
    fake::gMotorEnabledGlobal=false;
    CHECK(!hw.startVibration(1,400));
    fake::gMotorEnabledGlobal=true;
    CHECK(hw.startVibration(1,400));
    CHECK(fake::gMotorOn[0]==1 && !fake::gMotorOn[1]);
    hw.captureKPad(1,s,600);
    hw.tick(700);
    CHECK(fake::gMotorOn[0]==2);
    fake::gSpeakerEnabled[0]=true;
    CHECK(!hw.startSpeaker(1,700));
    CHECK(hw.speaker(1).phase==SpeakerPhase::Busy);
    CHECK(hw.speaker(1).packetsSent==0 && hw.speaker(1).lastCode==0);
    hw.stopSpeaker(1);
    CHECK(fake::gSpeakerEnabled[0]);
    CHECK(hw.speaker(1).phase==SpeakerPhase::Busy); // Kept until next attempt.
    fake::gSpeakerEnabled[0]=false;
    CHECK(hw.startSpeaker(1,700));
    CHECK(hw.speaker(1).step==SpeakerStep::OnRequested);
    CHECK(fake::gSpeakerHistory[0]==std::vector<int>{WPAD_SPEAKER_CMD_ON});
    fake::fireSpeaker(0,0); // ON callback.
    hw.tick(700);
    CHECK(hw.speaker(1).phase==SpeakerPhase::Starting);
    CHECK(hw.speaker(1).step==SpeakerStep::PlayRequested);
    CHECK(fake::gSpeakerHistory[0]==
          (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY}));
    CHECK(fake::gSendStreamCalls==0);
    fake::fireSpeaker(0,0); // PLAY callback authorises streaming.
    hw.tick(700);
    CHECK(hw.speaker(1).step==SpeakerStep::Streaming);
    for(unsigned t=716;t<1650;t+=16) {
        hw.captureKPad(1,s,t);
        hw.tick(t);
        if(hw.speaker(1).phase==SpeakerPhase::Stopping ||
           hw.speaker(1).step==SpeakerStep::OffRequested) fake::fireSpeaker(0,0);
    }
    CHECK(hw.speaker(1).phase==SpeakerPhase::Done);
    CHECK(hw.speaker(1).step==SpeakerStep::OffConfirmed);
    CHECK(hw.speaker(1).packetsSent==38);
    CHECK(hw.speaker(1).lastCode==0 && hw.speaker(1).error==0);
    CHECK(fake::gSpeakerHistory[0]==
          (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY,WPAD_SPEAKER_CMD_OFF}));
    CHECK(fake::gSentBytes==750 && fake::gMaxSentPacket<=20);
    CHECK(!fake::gSpeakerEnabled[0]);
    CHECK(hw.startSpeaker(1,1650));
    hw.stopSpeaker(1);
    fake::fireSpeaker(0,0); // ON callback with explicit stop: no PLAY.
    hw.tick(1670);
    CHECK(!fake::gSpeakerEnabled[0]);
    CHECK(fake::gSpeakerHistory[0].back()==WPAD_SPEAKER_CMD_OFF);
    fake::fireSpeaker(0,0); // OFF callback.
    hw.tick(1690);
    CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
    CHECK(hw.startVibration(1,1700));
    hw.suspend();
    CHECK(fake::gMotorOn[0]==2);
    hw.resume(1800);
    CHECK(!hw.vibrationActive(1));
    hw.captureKPad(1,s,2000);
    CHECK(hw.startSpeaker(1,2000));
    for(unsigned t=2000;t<=7000;t+=100) {
        hw.captureKPad(1,s,t);
        hw.tick(t);
    }
    CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
    CHECK(hw.speaker(1).error==-4 && hw.speaker(1).lastCode==-4);
    CHECK(hw.speaker(1).packetsSent==0);
    hw.stopSpeaker(1);
    fake::fireSpeaker(0,0); // Late ON callback: orphan OFF.
    hw.tick(7020);
    CHECK(!fake::gSpeakerEnabled[0]);
    fake::fireSpeaker(0,0);
    hw.shutdown();
}

static void testSpeakerProtocol() {
    auto s=wiimoteStatus();
    // ON then PLAY, each controlled by its callback; non-zero data, 20-byte
    // packets, sample-based cadence and wait for the last packet before OFF.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,100));
        CHECK(fake::gSpeakerHistory[0]==std::vector<int>{WPAD_SPEAKER_CMD_ON});
        CHECK(hw.speaker(1).phase==SpeakerPhase::Starting);
        CHECK(hw.speaker(1).step==SpeakerStep::OnRequested);
        CHECK(hw.speaker(1).packetsSent==0);
        hw.tick(100);
        CHECK(fake::gSendStreamCalls==0 && fake::gSpeakerHistory[0].size()==1);
        fake::fireSpeaker(0,0); // ON callback.
        hw.tick(100);
        CHECK(fake::gSpeakerHistory[0]==
              (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY}));
        CHECK(hw.speaker(1).step==SpeakerStep::PlayRequested);
        hw.captureKPad(1,s,160);
        hw.tick(160);
        CHECK(fake::gSendStreamCalls==0); // No stream before the PLAY callback.
        fake::fireSpeaker(0,0); // PLAY callback.
        hw.captureKPad(1,s,200);
        hw.tick(200);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        CHECK(hw.speaker(1).step==SpeakerStep::Streaming);
        CHECK(hw.speaker(1).packetsSent==1);
        CHECK(fake::gSentBytes==20 && fake::gMaxSentPacket==20);
        CHECK(fake::gSentData.size()==20);
        hw.captureKPad(1,s,213); hw.tick(213);
        CHECK(hw.speaker(1).packetsSent==1); // 40 samples at 3000 Hz: 14 ms.
        hw.captureKPad(1,s,214); hw.tick(214);
        CHECK(hw.speaker(1).packetsSent==2);
        uint64_t lastSendTime=0;
        for(uint64_t t=215;t<1000;t++) {
            hw.captureKPad(1,s,t);
            hw.tick(t);
            if(hw.speaker(1).packetsSent==38 && !lastSendTime) {
                lastSendTime=t;
                CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
                CHECK(hw.speaker(1).step==SpeakerStep::LastPacketWait);
            }
            if(lastSendTime && t<lastSendTime+7) {
                CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
                CHECK(fake::gSpeakerHistory[0].size()==2);
            }
            if(lastSendTime && t==lastSendTime+7) {
                CHECK(hw.speaker(1).phase==SpeakerPhase::Stopping);
                CHECK(fake::gSpeakerHistory[0]==
                      (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY,
                                        WPAD_SPEAKER_CMD_OFF}));
                break;
            }
        }
        CHECK(lastSendTime>0);
        CHECK(hw.speaker(1).packetsSent==38);
        CHECK(fake::gSentBytes==750 && fake::gMaxSentPacket==20);
        CHECK(fake::gSentData.size()==750 && fake::gSendStreamCalls==38);
        bool nonzero=false;
        for(uint8_t byte: fake::gSentData) if(byte) nonzero=true;
        CHECK(nonzero);
        for(int cmd: fake::gSpeakerHistory[0]) {
            CHECK(cmd!=WPAD_SPEAKER_CMD_MUTE && cmd!=WPAD_SPEAKER_CMD_UNMUTE);
        }
        fake::fireSpeaker(0,0); // OFF callback.
        hw.tick(710);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Done);
        CHECK(hw.speaker(1).step==SpeakerStep::OffConfirmed);
        CHECK(hw.speaker(1).packetsSent==38);
        CHECK(hw.speaker(1).error==0 && hw.speaker(1).lastCode==0);
        CHECK(!fake::gSpeakerEnabled[0]);
        hw.stopSpeaker(1); // Result kept until the next attempt or connection change.
        CHECK(hw.speaker(1).phase==SpeakerPhase::Done);
        CHECK(hw.speaker(1).step==SpeakerStep::OffConfirmed);
        CHECK(hw.speaker(1).packetsSent==38);
        hw.shutdown();
    }
    // Immediate API refusal.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        fake::gSpeakerControlResult[0]=-9;
        CHECK(!hw.startSpeaker(1,0));
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-9 && hw.speaker(1).lastCode==-9);
        CHECK(hw.speaker(1).step==SpeakerStep::OnRequested);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSpeakerHistory[0].empty());
        hw.shutdown();
    }
    // ON callback error: not owned, no stream and no OFF.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,-5);
        hw.tick(10);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-5 && hw.speaker(1).lastCode==-5);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSpeakerHistory[0]==std::vector<int>{WPAD_SPEAKER_CMD_ON});
        CHECK(fake::gSendStreamCalls==0);
        hw.shutdown();
    }
    // PLAY callback timeout: the same 5 s deadline covers both startup
    // commands; OFF is attempted and the failure is reported immediately.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(10);
        CHECK(hw.speaker(1).step==SpeakerStep::PlayRequested);
        for(uint64_t t=100;t<5000;t+=100) {
            hw.captureKPad(1,s,t);
            hw.tick(t);
            CHECK(hw.speaker(1).phase==SpeakerPhase::Starting);
        }
        hw.captureKPad(1,s,5000);
        hw.tick(5000);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-4 && hw.speaker(1).lastCode==-4);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSpeakerHistory[0]==
              (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY,
                                WPAD_SPEAKER_CMD_OFF}));
        CHECK(!fake::gSpeakerEnabled[0]);
        fake::fireSpeaker(0,0); // Late PLAY callback stays harmless.
        hw.tick(5010);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).packetsSent==0);
        hw.shutdown();
    }
    // PLAY callback error: ON owned the speaker, OFF is sent, code kept.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(10);
        fake::fireSpeaker(0,-6);
        hw.tick(20);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Stopping);
        CHECK(fake::gSpeakerHistory[0]==
              (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_PLAY,
                                WPAD_SPEAKER_CMD_OFF}));
        CHECK(fake::gSendStreamCalls==0 && !fake::gSpeakerEnabled[0]);
        fake::fireSpeaker(0,0);
        hw.tick(30);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).step==SpeakerStep::PlayRequested);
        CHECK(hw.speaker(1).error==-6 && hw.speaker(1).lastCode==-6);
        CHECK(hw.speaker(1).packetsSent==0);
        hw.shutdown();
    }
    // WENC failure: failure code and no packets sent.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        fake::gWencFail=true;
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(10);
        fake::fireSpeaker(0,0);
        hw.tick(20);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Stopping);
        CHECK(hw.speaker(1).error==-8 && hw.speaker(1).lastCode==-8);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSendStreamCalls==0);
        fake::fireSpeaker(0,0);
        hw.tick(30);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-8 && hw.speaker(1).lastCode==-8);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(!fake::gSpeakerEnabled[0]);
        hw.shutdown();
    }
    // Stream send error: API code kept, no bytes counted.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        fake::gStreamError=-12;
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(10);
        fake::fireSpeaker(0,0);
        hw.tick(20);
        CHECK(hw.speaker(1).error==-12 && hw.speaker(1).lastCode==-12);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSentBytes==0);
        fake::fireSpeaker(0,0);
        hw.tick(30);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-12 && hw.speaker(1).lastCode==-12);
        hw.shutdown();
    }
    // Streaming blocked: bounded playback timeout, no packets, OFF cleanup.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        fake::gCanSendStream=false;
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(0);
        fake::fireSpeaker(0,0);
        hw.tick(0);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        CHECK(hw.speaker(1).step==SpeakerStep::Streaming);
        for(uint64_t t=10;t<950;t+=10) {
            hw.captureKPad(1,s,t);
            hw.tick(t);
            CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        }
        hw.captureKPad(1,s,950);
        hw.tick(950); // 950 ms of playback: bounded.
        CHECK(hw.speaker(1).phase==SpeakerPhase::Stopping);
        CHECK(hw.speaker(1).error==-7 && hw.speaker(1).lastCode==-7);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSentBytes==0);
        CHECK(fake::gSpeakerHistory[0].back()==WPAD_SPEAKER_CMD_OFF);
        fake::fireSpeaker(0,0);
        hw.tick(960);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Failed);
        CHECK(hw.speaker(1).error==-7 && hw.speaker(1).lastCode==-7);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(!fake::gSpeakerEnabled[0]);
        hw.shutdown();
    }
    // Explicit stop during playback: OFF sent once, packets preserved, no
    // further data, late OFF callback completes.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(0);
        fake::fireSpeaker(0,0);
        hw.tick(0);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        hw.captureKPad(1,s,16);
        hw.tick(16);
        const uint32_t packets=hw.speaker(1).packetsSent;
        CHECK(packets>=2);
        hw.stopSpeaker(1);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Stopping);
        CHECK(fake::gSpeakerHistory[0].back()==WPAD_SPEAKER_CMD_OFF);
        CHECK(!fake::gSpeakerEnabled[0]);
        hw.captureKPad(1,s,32);
        hw.tick(32);
        CHECK(hw.speaker(1).packetsSent==packets);
        fake::fireSpeaker(0,0);
        hw.tick(40);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
        CHECK(hw.speaker(1).step==SpeakerStep::OffConfirmed);
        CHECK(hw.speaker(1).packetsSent==packets);
        hw.shutdown();
    }
    // Busy speaker left intact; diagnostics stay until the next attempt.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        fake::gSpeakerEnabled[0]=true;
        CHECK(!hw.startSpeaker(1,0));
        CHECK(hw.speaker(1).phase==SpeakerPhase::Busy);
        CHECK(hw.speaker(1).packetsSent==0);
        hw.stopSpeaker(1);
        CHECK(fake::gSpeakerEnabled[0]);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Busy);
        CHECK(fake::gSpeakerHistory[0].empty());
        fake::gSpeakerEnabled[0]=false;
        CHECK(hw.startSpeaker(1,100));
        CHECK(hw.speaker(1).phase==SpeakerPhase::Starting);
        CHECK(hw.speaker(1).step==SpeakerStep::OnRequested);
        hw.shutdown();
        fake::fireSpeaker(0,0); // Complete the outstanding ON after shutdown.
    }
    // Suspension during startup sends OFF, clears the attempt and late
    // callbacks stay harmless.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        hw.suspend();
        CHECK(!fake::gSpeakerEnabled[0]);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
        CHECK(hw.speaker(1).packetsSent==0);
        CHECK(fake::gSpeakerHistory[0]==
              (std::vector<int>{WPAD_SPEAKER_CMD_ON,WPAD_SPEAKER_CMD_OFF}));
        fake::fireSpeaker(0,0); // Late ON completion.
        hw.resume(1000);
        hw.captureKPad(1,s,1000);
        hw.tick(1000);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
        hw.shutdown();
    }
    // Disconnection clears ownership and diagnostics.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(10);
        fake::fireSpeaker(0,0);
        hw.tick(20);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        hw.captureKPad(1,s,100);
        hw.tick(100);
        CHECK(hw.speaker(1).packetsSent>0);
        hw.invalidateSource(1);
        CHECK(!fake::gSpeakerEnabled[0]);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
        CHECK(hw.speaker(1).packetsSent==0 && hw.speaker(1).step==SpeakerStep::Idle);
        fake::fireSpeaker(0,0); // OFF callback frees the slot.
        hw.tick(110);
        hw.shutdown();
    }
    // Concurrent channels/owners: a busy external speaker is left intact,
    // another channel still plays, and a second attempt while active is
    // refused without resetting the current status.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,s,0);
        hw.captureKPad(2,nunchukStatus(),0);
        fake::gSpeakerEnabled[1]=true;
        CHECK(!hw.startSpeaker(2,0));
        CHECK(hw.speaker(2).phase==SpeakerPhase::Busy);
        hw.stopSpeaker(2);
        CHECK(fake::gSpeakerEnabled[1]);
        CHECK(hw.startSpeaker(1,0));
        fake::fireSpeaker(0,0);
        hw.tick(0);
        fake::fireSpeaker(0,0);
        hw.tick(0);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        CHECK(!hw.startSpeaker(1,0)); // Concurrent attempt refused.
        CHECK(hw.speaker(1).phase==SpeakerPhase::Playing);
        CHECK(hw.speaker(1).packetsSent>0);
        hw.stopSpeaker(1);
        CHECK(fake::gSpeakerEnabled[1]);
        CHECK(fake::gSpeakerHistory[1].empty());
        fake::fireSpeaker(0,0);
        hw.tick(10);
        CHECK(hw.speaker(1).phase==SpeakerPhase::Idle);
        CHECK(!hw.speaker(1).owned);
        hw.shutdown();
        CHECK(fake::gSpeakerEnabled[1]);
        CHECK(fake::gSpeakerHistory[1].empty());
    }
}

static void testAdapter() {
    Hardware hw;
    CHECK(hw.init());
    CHECK(hw.gameCube().status==GameCubeAdapterStatus::Absent);
    HIDDevice d{};
    d.vid=0x1234; d.pid=0x5678;
    CHECK(fake::gAttachCb(nullptr,&d,HID_DEVICE_ATTACH)==0);
    CHECK(fake::gWrites.empty() && fake::gReads.empty());
    attachOfficial();
    CHECK(fake::gWrites.size()==1 && fake::gWrites.front().data[0]==0x13);
    completeWrites();
    deliverReport(0x24);
    CHECK(!hw.startGameCubeVibration(1,0));
    deliverReport(0x14);
    CHECK(hw.gameCube().hasReport);
    CHECK(!hw.startGameCubeVibration(0,0));
    CHECK(hw.startGameCubeVibration(1,20));
    CHECK(completeWrites()==std::vector<uint8_t>{2});
    hw.tick(319);
    CHECK(hw.gameCubeVibrationMask()==2);
    hw.tick(320);
    CHECK(completeWrites()==std::vector<uint8_t>{0});
    detachOfficial();
    CHECK(!hw.gameCube().hasReport);
    fake::completeRead(0,-1);
    attachOfficial();
    completeWrites();
    deliverReport(0x14);
    CHECK(hw.startGameCubeVibration(1,400));
    CHECK(fake::gReads.size()==1);
    hw.shutdown();
    CHECK(fake::stoppedBeforeDelete && fake::gDelClientCalls==1);
    completeWrites();
    deliverReport(0x14);
    CHECK(fake::gReads.empty() && fake::gWrites.empty());
    CHECK(!hw.gameCube().hasReport);
}

static void testSensorArbiter() {
    // Cancel a request before the hardware acknowledges it. Both IR and
    // MotionPlus can become active late, even after a disable was sent.
    for(bool ir:{true,false}) {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        const auto plain=wiimoteStatus();
        hw.captureKPad(1,plain,0);
        const auto first=ir?SensorKind::Infrared:SensorKind::MotionPlus;
        const auto other=ir?SensorKind::MotionPlus:SensorKind::Infrared;
        CHECK(hw.selectSensor(1,first,10));
        CHECK(hw.selectSensor(1,other,20));
        auto starts=[&]{ return ir?fake::gEnableMplsCalls[0]:fake::gEnableDpdCalls[0]; };
        hw.tick(30);
        CHECK(hw.sensorRestoring(1) && starts()==0);
        if(ir) fake::gDpd[0]=true;
        else fake::gMplsActive[0]=true;
        hw.captureKPad(1,ir?plain:mplsStatus(),40);
        hw.tick(40);
        CHECK(hw.sensorRestoring(1) && starts()==0);
        fake::gDpd[0]=fake::gMplsActive[0]=false;
        hw.captureKPad(1,plain,50);
        hw.tick(50);
        CHECK(!hw.sensorRestoring(1) && starts()==1);
        hw.shutdown();
    }
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        hw.captureKPad(1,wiimoteStatus(),0);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,10));
        CHECK(hw.selectSensor(1,SensorKind::Infrared,20));
        for(uint64_t t=100;t<=5000;t+=100) {
            hw.captureKPad(1,wiimoteStatus(),t);
            hw.tick(t);
            CHECK(hw.sensorRestoring(1) && fake::gEnableDpdCalls[0]==0);
        }
        hw.tick(5010);
        CHECK(!hw.sensorRestoring(1) && fake::gEnableDpdCalls[0]==1);
        hw.shutdown();
    }
    // No sensor in Tilt: zero activation calls.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        auto s=wiimoteStatus();
        hw.captureKPad(1,s,0);
        CHECK(hw.selectSensor(1,SensorKind::None,10));
        CHECK(fake::gEnableMplsCalls[0]==0 && fake::gEnableDpdCalls[0]==0);
        CHECK(hw.selectedSensor(1)==SensorKind::None);
        hw.shutdown();
    }
    // IR then MotionPlus: stop once, wait for DPD return, latest choice wins.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        auto s=wiimoteStatus();
        hw.captureKPad(1,s,0);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,10));
        CHECK(fake::gEnableDpdCalls[0]==1);
        CHECK(hw.infrared(1).phase==SensorPhase::Requested);
        fake::gDpd[0]=true;
        auto p=s;
        p.posValid=1;
        p.pos={0.2f,0.3f};
        hw.captureKPad(1,p,20);
        CHECK(hw.infrared(1).phase==SensorPhase::Confirmed);
        CHECK(hw.pad(1).pointerValid);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,30));
        CHECK(fake::gDisableDpdCalls[0]==1);
        CHECK(fake::gEnableMplsCalls[0]==0);
        CHECK(hw.sensorRestoring(1));
        CHECK(hw.selectedSensor(1)==SensorKind::MotionPlus);
        CHECK(!hw.pad(1).pointerValid);
        hw.tick(100); // Late restoration: still no concurrent start.
        CHECK(fake::gEnableMplsCalls[0]==0);
        CHECK(hw.sensorRestoring(1));
        fake::gDpd[0]=false;
        hw.tick(110);
        CHECK(!hw.sensorRestoring(1));
        CHECK(fake::gEnableMplsCalls[0]==1);
        CHECK(fake::gMplsMode[0]==WPAD_MPLS_MODE_MPLS_ONLY);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Requested);
        fake::gMplsActive[0]=true;
        auto mp=mplsStatus();
        hw.captureKPad(1,mp,120);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Confirmed);
        CHECK(hw.pad(1).mplusValid);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,200));
        CHECK(fake::gDisableMplsCalls[0]==1);
        CHECK(fake::gEnableDpdCalls[0]==1);
        CHECK(hw.sensorRestoring(1));
        // Quick round trip: latest choice is MotionPlus again.
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,210));
        CHECK(hw.sensorRestoring(1));
        CHECK(fake::gDisableMplsCalls[0]==1);
        CHECK(fake::gEnableDpdCalls[0]==1);
        fake::gMplsActive[0]=false;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_NONE;
        hw.tick(215);
        CHECK(hw.sensorRestoring(1)); // Extension code still shows MotionPlus.
        hw.captureKPad(1,s,220);
        hw.tick(220);
        CHECK(!hw.sensorRestoring(1));
        CHECK(fake::gEnableMplsCalls[0]==2);
        CHECK(fake::gEnableDpdCalls[0]==1);
        // Disconnect during restoration: no deferred command afterwards.
        fake::gMplsActive[0]=true;
        hw.captureKPad(1,mp,300);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Confirmed);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,310));
        CHECK(hw.sensorRestoring(1));
        hw.invalidateSource(1);
        CHECK(!hw.sensorRestoring(1));
        CHECK(hw.selectedSensor(1)==SensorKind::None);
        const int mplsCalls=fake::gEnableMplsCalls[0];
        const int dpdCalls=fake::gEnableDpdCalls[0];
        fake::gDpd[0]=false;
        fake::gMplsActive[0]=false;
        hw.tick(400);
        hw.tick(6000);
        CHECK(fake::gEnableMplsCalls[0]==mplsCalls);
        CHECK(fake::gEnableDpdCalls[0]==dpdCalls);
        // A fresh connection can request a sensor again after the loss.
        auto fresh=wiimoteStatus();
        hw.captureKPad(1,fresh,7000);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,7010));
        CHECK(fake::gEnableDpdCalls[0]==dpdCalls+1);
        hw.shutdown();
    }
    // Restoration timeout: unavailable, no concurrent start, stays blocked.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        auto s=wiimoteStatus();
        hw.captureKPad(1,s,0);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,10));
        fake::gDpd[0]=true;
        auto p=s;
        p.posValid=1;
        hw.captureKPad(1,p,20);
        CHECK(hw.infrared(1).phase==SensorPhase::Confirmed);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,30));
        CHECK(fake::gDisableDpdCalls[0]==1);
        CHECK(hw.sensorRestoring(1));
        for(uint64_t t=100;t<5030;t+=100) {
            hw.captureKPad(1,s,t);
            hw.tick(t);
        }
        CHECK(hw.sensorRestoring(1));
        CHECK(fake::gEnableMplsCalls[0]==0);
        hw.captureKPad(1,s,5030);
        hw.tick(5030);
        CHECK(!hw.sensorRestoring(1));
        CHECK(hw.sensorUnavailable(1));
        CHECK(hw.selectedSensor(1)==SensorKind::None);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Failed);
        CHECK(fake::gEnableMplsCalls[0]==0);
        CHECK(!hw.selectSensor(1,SensorKind::Infrared,5040));
        CHECK(hw.sensorUnavailable(1));
        CHECK(fake::gEnableDpdCalls[0]==1 && fake::gEnableMplsCalls[0]==0);
        hw.captureKPad(1,s,10000);
        hw.tick(10000);
        CHECK(fake::gEnableDpdCalls[0]==1 && fake::gEnableMplsCalls[0]==0);
        hw.shutdown();
    }
    // Preserve sensors already active on entry.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        auto s=wiimoteStatus();
        fake::gDpd[0]=true;
        hw.captureKPad(1,s,0);
        CHECK(hw.selectSensor(1,SensorKind::Infrared,10));
        CHECK(fake::gEnableDpdCalls[0]==0);
        CHECK(hw.infrared(1).phase==SensorPhase::Confirmed);
        CHECK(hw.infrared(1).initiallyEnabled && !hw.infrared(1).changed);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,20));
        CHECK(fake::gDisableDpdCalls[0]==0);
        CHECK(fake::gEnableMplsCalls[0]==1);
        CHECK(!hw.sensorRestoring(1));
        hw.shutdown();

        Hardware mpHw;
        resetFake();
        CHECK(mpHw.init());
        fake::gMplsActive[0]=true;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_ONLY;
        mpHw.captureKPad(1,wiimoteStatus(),0);
        CHECK(mpHw.selectSensor(1,SensorKind::MotionPlus,10));
        CHECK(fake::gEnableMplsCalls[0]==0);
        auto mp=mplsStatus();
        fake::gMplsActive[0]=true;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_ONLY;
        mpHw.captureKPad(1,mp,20);
        CHECK(mpHw.motionPlus(1).phase==SensorPhase::Confirmed);
        CHECK(mpHw.selectSensor(1,SensorKind::None,30));
        CHECK(fake::gDisableMplsCalls[0]==0);
        CHECK(!mpHw.sensorRestoring(1));
        mpHw.shutdown();
    }
    // Return to the initial SDK mode after leaving the tab (B/None).
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        fake::gMplsActive[0]=true;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_NUNCHUK;
        hw.captureKPad(1,wiimoteStatus(),0);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,10));
        CHECK(fake::gEnableMplsCalls[0]==1);
        CHECK(fake::gMplsMode[0]==WPAD_MPLS_MODE_MPLS_ONLY);
        fake::gMplsActive[0]=true;
        hw.captureKPad(1,mplsStatus(),20);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Confirmed);
        CHECK(hw.selectSensor(1,SensorKind::None,30));
        CHECK(fake::gEnableMplsCalls[0]==2);
        CHECK(fake::gMplsMode[0]==WPAD_MPLS_MODE_MPLS_NUNCHUK);
        CHECK(hw.sensorRestoring(1));
        hw.tick(40);
        CHECK(!hw.sensorRestoring(1));
        CHECK(fake::gEnableMplsCalls[0]==2);
        CHECK(hw.selectedSensor(1)==SensorKind::None);
        hw.shutdown();
    }
    // Explicit retry after an unconfirmed MotionPlus request starts again.
    {
        resetFake();
        Hardware hw;
        CHECK(hw.init());
        auto s=wiimoteStatus();
        hw.captureKPad(1,s,0);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,10));
        CHECK(hw.motionPlus(1).phase==SensorPhase::Requested);
        for(uint64_t t=100;t<=5000;t+=100) {
            hw.captureKPad(1,s,t);
            hw.tick(t);
        }
        hw.captureKPad(1,s,5010);
        hw.tick(5010);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Failed);
        hw.captureKPad(1,s,5020);
        hw.tick(5020);
        CHECK(!hw.sensorRestoring(1));
        const int enables=fake::gEnableMplsCalls[0];
        CHECK(enables==1);
        CHECK(hw.selectSensor(1,SensorKind::MotionPlus,5030));
        CHECK(fake::gEnableMplsCalls[0]==enables+1);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Requested);
        fake::gMplsActive[0]=true;
        fake::gMplsMode[0]=WPAD_MPLS_MODE_MPLS_ONLY;
        hw.captureKPad(1,mplsStatus(),5040);
        CHECK(hw.motionPlus(1).phase==SensorPhase::Confirmed);
        hw.shutdown();
    }
}

int main() {
    resetFake(); testBatteryUnknownLevels();
    resetFake(); testSensors();
    resetFake(); testMotionPlusDiagnostics();
    resetFake(); testOutputs();
    resetFake(); testSpeakerProtocol();
    resetFake(); testAdapter();
    resetFake(); testSensorArbiter();
}
