#include "finish.hpp"
// Host tests for the portable connection diagnostic and CSV export.
#include "connection.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
using namespace testpad;
using namespace testpad::diag;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(false)

namespace {
ConnectionRead goodRead(int extension=0,int battery=2,bool batteryValid=true) {
    ConnectionRead r;
    r.sampled=true;
    r.samples=1;
    r.kpadError=0;
    r.hasWpadError=true;
    r.wpadError=0;
    r.hasExtension=true;
    r.extension=extension;
    r.batteryKnown=true;
    r.batteryRaw=battery;
    r.batteryValid=batteryValid;
    return r;
}
ConnectionRead waitRead(int kpadError=0,int wpadError=0,bool hasWpad=false) {
    ConnectionRead r;
    r.sampled=true;
    r.samples=0;
    r.kpadError=kpadError;
    r.hasWpadError=hasWpad;
    r.wpadError=wpadError;
    return r;
}
ConnectionRead errorRead(int kpadError,int wpadError=0,bool hasWpad=false) {
    ConnectionRead r;
    r.sampled=true;
    r.samples=1;
    r.kpadError=kpadError;
    r.hasWpadError=hasWpad;
    r.wpadError=wpadError;
    return r;
}
ConnectionProbe probe(ProbeOutcome outcome,int raw) {
    ConnectionProbe p;
    p.outcome=outcome;
    p.raw=raw;
    return p;
}
struct StepResult {
    ConnectionEffectUpdate update;
    bool observeStopped=false;
};

struct Sim {
    ConnectionController c;
    uint64_t rawNow=1000;
    int ch=1;
    int nextChannel=1;
    Frame frame{};
    ConnectionRead read=goodRead();
    ConnectionHardware hw{};

    Sim(int channel=1,ConnectionRead initial=goodRead())
        : ch(channel),nextChannel(channel),read(initial) {
        frame[0]={Read::Good,{}};
        frame[0].sample.kind=Kind::GamePad;
        frame[ch]={Read::Good,{}};
        frame[ch].sample.kind=Kind::Remote;
        frame[ch].sample.extension=0;
        c.open(ch,rawNow,&read);
    }
    void setExtension(int extension) {
        read.hasExtension=true;
        read.extension=extension;
        frame[ch].sample.extension=extension;
        frame[ch].sample.kind=family(extension);
    }
    StepResult step(uint64_t dt=16,const ConnectionRead* overrideRead=nullptr,
                    const ConnectionProbe* pr=nullptr,bool decodedLost=false,
                    const ConnectionHardware* overrideHw=nullptr) {
        rawNow+=dt;
        const ConnectionRead& r=overrideRead?*overrideRead:read;
        StepResult result;
        result.observeStopped=c.observe(rawNow,ch,r,decodedLost,pr);
        const ConnectionHardware& feedback=overrideHw?*overrideHw:hw;
        result.update=c.update(rawNow,nextChannel,frame,feedback,r,decodedLost);
        return result;
    }
    ConnectionEffectUpdate pressRaw(int slot,unsigned bits,uint64_t dt=16) {
        frame[slot].sample.buttons=0;
        step(dt);
        frame[slot].sample.buttons=bits;
        return step(dt).update;
    }
    ConnectionEffectUpdate releaseRaw(int slot,uint64_t dt=16) {
        frame[slot].sample.buttons=0;
        return step(dt).update;
    }
    ConnectionEffectUpdate press(int slot,unsigned bits,uint64_t dt=16) {
        pressRaw(slot,bits,dt);
        return releaseRaw(slot,dt);
    }
    void goodFor(uint64_t duration,uint64_t dt=50) {
        for(uint64_t e=0;e<duration;e+=dt) step(dt);
    }
    int countEvents(ConnectionEventType type) const {
        int n=0;
        for(int i=0;i<c.eventCount();i++) if(c.eventAt(i).type==type) n++;
        return n;
    }
    ConnectionEvent findLast(ConnectionEventType type) const {
        ConnectionEvent found{};
        for(int i=0;i<c.eventCount();i++) {
            const ConnectionEvent ev=c.eventAt(i);
            if(ev.type==type) found=ev;
        }
        return found;
    }
};

std::string fieldAt(const std::string& line,int index) {
    int current=0;
    bool quoted=false;
    std::string field;
    for(std::size_t i=0;i<line.size();i++) {
        char c=line[i];
        if(quoted) {
            if(c=='"') {
                if(i+1<line.size() && line[i+1]=='"') { field+='"'; i++; }
                else quoted=false;
            } else field+=c;
        } else if(c=='"') quoted=true;
        else if(c==',') {
            if(current==index) return field;
            current++;
            field.clear();
        } else field+=c;
    }
    return current==index?field:std::string("<missing>");
}

int fieldCount(const std::string& line) {
    int count=1;
    bool quoted=false;
    for(char c:line) {
        if(c=='"') quoted=!quoted;
        else if(c==',' && !quoted) count++;
    }
    return count;
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    for(char c:text) {
        if(c=='\n') { lines.push_back(line); line.clear(); }
        else line+=c;
    }
    if(!line.empty()) lines.push_back(line);
    return lines;
}

void startVibration(Sim& s) {
    // Select Vibration then start; returns after the start action was accepted.
    s.pressRaw(0,Right);
    s.releaseRaw(0);
    auto up=s.pressRaw(0,A);
    CHECK(up.action==ConnectionEffectAction::StartVibration);
    CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
    s.releaseRaw(0);
}

void testWaitsAndErrors() {
    Sim s;
    s.goodFor(100);
    const auto before=s.c.totals();
    ConnectionRead r=waitRead(-1);
    s.step(16,&r);
    r=waitRead(-4);
    s.step(16,&r);
    r=waitRead(0);
    s.step(16,&r);
    r=waitRead(0,-2,true);
    s.step(16,&r);
    r=waitRead(0,-7,true);
    s.step(16,&r);
    CHECK(s.c.totals().waits-before.waits==5);
    CHECK(s.c.totals().kpadErrors==0 && s.c.totals().wpadErrors==0);
    ConnectionRead noStatus=waitRead(0);
    s.step(16,&noStatus);
    const auto& rec=s.c.lastFrame();
    CHECK(!rec.hasWpadError && rec.hasSamples && rec.samples==0);

    ConnectionRead bad=errorRead(-9);
    const int startEvents=s.countEvents(ConnectionEventType::Error);
    for(int i=0;i<40;i++) s.step(4,&bad);
    CHECK(s.c.totals().kpadErrors==40);
    CHECK(s.countEvents(ConnectionEventType::Error)==startEvents+1);
    CHECK(s.c.lastFrame().hasKpadError && s.c.lastFrame().kpadError==-9);
    ConnectionRead bad2=errorRead(-10);
    s.step(4,&bad2);
    CHECK(s.c.totals().kpadErrors==41);
    CHECK(s.countEvents(ConnectionEventType::Error)==startEvents+2);
    ConnectionRead wbad=errorRead(0,-12,true);
    s.step(4,&wbad);
    CHECK(s.c.totals().wpadErrors==1);
    CHECK(s.countEvents(ConnectionEventType::Error)==startEvents+4);
    s.step(4,&s.read);
    CHECK(s.countEvents(ConnectionEventType::Error)==startEvents+5);
    CHECK(s.findLast(ConnectionEventType::Error).record.result==ConnectionResult::Recover);
    bool sawChange=false,sawWpadStart=false;
    for(int i=0;i<s.c.eventCount();i++) {
        const auto ev=s.c.eventAt(i);
        if(ev.type!=ConnectionEventType::Error) continue;
        if(ev.record.result==ConnectionResult::Change && ev.record.kpadError==-10)
            sawChange=true;
        if(ev.record.result==ConnectionResult::Start && ev.record.wpadError==-12)
            sawWpadStart=true;
    }
    CHECK(sawChange && sawWpadStart);
}

void testSilenceAndLoopDelay() {
    Sim s;
    s.step(100);
    s.step(100); // last good at piste 200
    ConnectionRead wait=waitRead(0);
    for(int i=0;i<5;i++) s.step(50,&wait); // clock 450, gap 250 since good 200
    CHECK(s.c.totals().gaps==1);
    CHECK(s.countEvents(ConnectionEventType::SilenceStart)==1);
    CHECK(s.c.status()==ConnectionStatus::Silence);
    s.step(50,&wait);
    CHECK(s.c.totals().gaps==1);
    s.step(100,&s.read); // clock 600, duration 400
    CHECK(s.c.totals().gaps==1);
    CHECK(s.countEvents(ConnectionEventType::SilenceEnd)==1);
    const auto end=s.findLast(ConnectionEventType::SilenceEnd);
    CHECK(end.record.hasDuration && end.record.durationMs==400);
    CHECK(s.c.status()==ConnectionStatus::Receiving);
    CHECK(s.c.longestGapMs()>=400);
    // Short loss < 250 ms is not an interruption.
    for(int i=0;i<5;i++) s.step(40,&wait);
    s.step(16,&s.read);
    CHECK(s.c.totals().gaps==1);
    // Long loop pause between two good readings still detects one silence.
    s.step(600,&s.read);
    CHECK(s.c.totals().gaps==2);
    CHECK(s.countEvents(ConnectionEventType::LoopGap)>=1);
    CHECK(s.findLast(ConnectionEventType::LoopGap).record.frameGapMs==600);
    CHECK(s.countEvents(ConnectionEventType::Disconnect)==0);
    CHECK(!s.c.confirmedDisconnected());
    // Separate silences.
    for(int i=0;i<2;i++) {
        for(int j=0;j<6;j++) s.step(50,&wait);
        s.step(100,&s.read);
    }
    CHECK(s.c.totals().gaps==4);
    CHECK(s.countEvents(ConnectionEventType::SilenceStart)==4);
    CHECK(s.countEvents(ConnectionEventType::SilenceEnd)==4);
}

void testDisconnectProbeProAndAbsence() {
    Sim s;
    s.goodFor(300);
    CHECK(s.countEvents(ConnectionEventType::Reconnect)==0);
    const ConnectionProbe nc=probe(ProbeOutcome::NoController,-1);
    ConnectionRead wait=waitRead(0);
    s.step(300,&wait,&nc);
    CHECK(s.countEvents(ConnectionEventType::Absence)==1);
    CHECK(s.countEvents(ConnectionEventType::Disconnect)==0);
    CHECK(!s.c.confirmedDisconnected());
    s.step(100,&wait,&nc); // too early: gate ignores
    CHECK(s.countEvents(ConnectionEventType::Disconnect)==0);
    const auto busy=probe(ProbeOutcome::NotReady,-2);
    s.step(250,&wait,&busy);
    s.step(250,&wait,&nc);
    CHECK(s.countEvents(ConnectionEventType::Disconnect)==0);
    s.step(250,&wait,&nc);
    CHECK(s.countEvents(ConnectionEventType::Disconnect)==1);
    CHECK(s.c.confirmedDisconnected());
    CHECK(s.c.totals().disconnects==1);
    s.step(250,&wait,&nc);
    s.step(250,&wait,&nc);
    CHECK(s.c.totals().disconnects==1);
    CHECK(s.countEvents(ConnectionEventType::Absence)==1);
    // A Pro controller is not a Wiimote reconnect.
    ConnectionRead pro=goodRead(31);
    s.step(100,&pro);
    CHECK(s.c.status()==ConnectionStatus::OtherController);
    CHECK(s.countEvents(ConnectionEventType::OtherController)==1);
    CHECK(s.c.totals().reconnects==0);
    s.step(100,&s.read);
    CHECK(s.countEvents(ConnectionEventType::Reconnect)==1);
    CHECK(s.c.totals().reconnects==1);
    CHECK(s.c.status()==ConnectionStatus::Receiving);
    // Feeding another channel directly is ignored.
    Sim o(1);
    o.goodFor(100);
    o.rawNow+=100;
    CHECK(!o.c.observe(o.rawNow,2,goodRead(),false,nullptr));
    // Extension 253 signals first absence but keeps the two-probe rule.
    Sim e;
    e.goodFor(100);
    ConnectionRead gone=goodRead();
    gone.extension=253;
    e.step(16,&gone);
    CHECK(e.countEvents(ConnectionEventType::Absence)==1);
    CHECK(!e.c.confirmedDisconnected());
    e.step(250,&gone,&nc);
    CHECK(!e.c.confirmedDisconnected());
    e.step(250,&gone,&nc);
    CHECK(e.c.confirmedDisconnected());
    // Read-layer NO_CONTROLLER signal.
    Sim n;
    n.goodFor(100);
    ConnectionRead sig=errorRead(0,-1,true);
    sig.noControllerSignal=true;
    n.step(16,&sig);
    CHECK(n.countEvents(ConnectionEventType::Absence)==1);
}

void testBatteryZeroAndUnknown() {
    Sim s(1,goodRead(0,0,true));
    CHECK(s.c.hasLastLevel() && s.c.lastLevel()==0);
    CHECK(s.countEvents(ConnectionEventType::Battery)==1);
    ConnectionRead bad=goodRead(0,5,false);
    s.step(100,&bad);
    CHECK(s.c.lastLevel()==0 && s.c.hasLastLevel());
    CHECK(s.c.lastFrame().hasBatteryRaw && s.c.lastFrame().batteryRaw==5);
    CHECK(!s.c.lastFrame().batteryValid);
    CHECK(s.c.lastFrame().hasLastLevel && s.c.lastFrame().lastLevel==0);
    CHECK(s.c.lastFrame().levelAgeMs==100);
    CHECK(s.c.levelAgeMs()==100);
    ConnectionRead unknown=goodRead();
    unknown.batteryKnown=false;
    s.step(100,&unknown);
    CHECK(s.c.lastLevel()==0 && s.c.levelAgeMs()==200);
    CHECK(!s.c.lastFrame().hasBatteryRaw);
    s.step(100,&s.read);
    CHECK(s.c.levelAgeMs()==0);
    CHECK(s.countEvents(ConnectionEventType::Battery)==1);
    ConnectionRead three=goodRead(0,3,true);
    s.step(100,&three);
    CHECK(s.c.lastLevel()==3);
    CHECK(s.countEvents(ConnectionEventType::Battery)==2);
}

void testRefusalsAndEffects() {
    // Refusal before one second of stability.
    {
        Sim s;
        s.goodFor(100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        CHECK(s.c.selectedMode()==ConnectionMode::Vibration);
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::None);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.findLast(ConnectionEventType::StartRefused).record.result==
              ConnectionResult::Unstable);
        s.releaseRaw(0);
    }
    // Sensor transition refusal.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.hw.sensorTransition=true;
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::None);
        CHECK(s.findLast(ConnectionEventType::StartRefused).record.result==
              ConnectionResult::SensorTransition);
        s.releaseRaw(0);
        s.hw.sensorTransition=false;
    }
    // Pending hardware command refusal.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.hw.vibrationActive=true;
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::None);
        CHECK(s.findLast(ConnectionEventType::StartRefused).record.result==
              ConnectionResult::Pending);
        s.releaseRaw(0);
    }
    // No fresh reading refuses the start.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        ConnectionRead wait=waitRead(0);
        s.read=wait;
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::None);
        CHECK(s.findLast(ConnectionEventType::StartRefused).record.result==
              ConnectionResult::NotFresh);
        s.releaseRaw(0);
    }
    // Vibration: immediate first pulse, 3 s spacing, at most ten, 30 s max.
    {
        Sim s;
        s.goodFor(1100);
        auto up=s.pressRaw(0,Right);
        (void)up;
        s.releaseRaw(0);
        up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartVibration);
        CHECK(s.c.effectPhaseActive() &&
              s.c.activePhase()==ConnectionPhase::Vibration);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        std::vector<uint64_t> times;
        times.push_back(s.c.elapsedMs());
        int pulses=1;
        uint64_t pulseUntil=s.c.elapsedMs()+300;
        bool stopped=false;
        bool sawTimeoutResult=false;
        for(int i=0;i<320 && !stopped;i++) {
            s.hw.vibrationActive=s.c.elapsedMs()<pulseUntil;
            StepResult sr=s.step(100,&s.read);
            if(sr.update.action==ConnectionEffectAction::StartVibration) {
                pulses++;
                times.push_back(s.c.elapsedMs());
                CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
                pulseUntil=s.c.elapsedMs()+300;
            } else if(sr.update.action==ConnectionEffectAction::StopEffect) {
                stopped=true;
                sawTimeoutResult=s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
                                 StopReason::Timeout;
            }
        }
        CHECK(pulses==10);
        CHECK(s.c.totals().lastEffectResult==ConnectionResult::Done);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).lastEffectResult==ConnectionResult::Done);
        CHECK(times.back()==s.c.totals().lastEffectTimeMs);
        for(std::size_t i=1;i<times.size();i++)
            CHECK(times[i]-times[i-1]>=3000);
        CHECK(stopped && sawTimeoutResult);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==StopReason::Timeout);
        const uint64_t stopAt=s.c.elapsedMs();
        // Cooldown blocks a start within 500 ms after the phase stop.
        s.hw.vibrationActive=false;
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::None);
        CHECK(s.findLast(ConnectionEventType::StartRefused).record.result==
              ConnectionResult::Cooldown);
        s.releaseRaw(0);
        CHECK(s.c.elapsedMs()-stopAt<500);
        s.goodFor(1100);
        up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartVibration);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        // A/Stop stops the outputs and returns to passive observation.
        up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StopEffect);
        CHECK(!s.c.effectPhaseActive() &&
              s.c.activePhase()==ConnectionPhase::Observation);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==StopReason::User);
        // Holding A never restarts or repeats.
        for(int i=0;i<8;i++) {
            auto held=s.step(16).update;
            CHECK(held.action==ConnectionEffectAction::None);
        }
        s.releaseRaw(0);
        s.step(600);
        CHECK(!s.c.effectPhaseActive());
    }
    // Sound: five sounds spaced 6 s, hardware failure cuts the phase.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        CHECK(s.c.selectedMode()==ConnectionMode::Sound);
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartSound);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        std::vector<uint64_t> times;
        times.push_back(s.c.elapsedMs());
        int sounds=1;
        uint64_t soundUntil=s.c.elapsedMs()+600;
        bool stopped=false;
        for(int i=0;i<320 && !stopped;i++) {
            s.hw.speakerActive=s.c.elapsedMs()<soundUntil;
            StepResult sr=s.step(100,&s.read);
            if(sr.update.action==ConnectionEffectAction::StartSound) {
                sounds++;
                times.push_back(s.c.elapsedMs());
                CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
                soundUntil=s.c.elapsedMs()+600;
            } else if(sr.update.action==ConnectionEffectAction::StopEffect) {
                stopped=true;
            }
        }
        CHECK(sounds==5);
        for(std::size_t i=1;i<times.size();i++)
            CHECK(times[i]-times[i-1]>=6000);
        CHECK(stopped);
        CHECK(s.c.phaseTotals(ConnectionPhase::Sound).stopReason==StopReason::Timeout);
    }
    // Effect failure cuts outputs immediately and records the reason.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.hw.vibrationActive=false;
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartVibration);
        const auto stop=s.c.effectResult(s.rawNow,false,-1);
        CHECK(stop==ConnectionEffectAction::StopEffect);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::EffectFailure);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).lastEffectResult==
              ConnectionResult::Failed);
        CHECK(s.findLast(ConnectionEventType::PhaseStop).record.stopReason==
              StopReason::EffectFailure);
        s.releaseRaw(0);
    }
    // Observable speaker failure while a sound phase runs.
    {
        Sim s;
        s.goodFor(1100);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartSound);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        s.hw.speakerFailed=true;
        up=s.step(100).update;
        CHECK(up.action==ConnectionEffectAction::StopEffect);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Sound).stopReason==
              StopReason::EffectFailure);
    }
}

void testCutsAndAttribution() {
    // Clear error cuts vibration and is attributed to the active phase.
    {
        Sim s;
        s.goodFor(1100);
        startVibration(s);
        ConnectionRead bad=errorRead(-9);
        StepResult sr=s.step(16,&bad);
        CHECK(sr.observeStopped);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::ClearError);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).kpadErrors==1);
        const auto ev=s.findLast(ConnectionEventType::PhaseStop);
        CHECK(ev.record.phase==ConnectionPhase::Vibration);
        CHECK(ev.record.stopReason==StopReason::ClearError);
    }
    // Silence cuts vibration and remains attributed to Vibration.
    {
        Sim s;
        s.goodFor(1100);
        startVibration(s);
        ConnectionRead wait=waitRead(0);
        bool stopped=false;
        for(int i=0;i<6 && !stopped;i++) stopped=s.step(50,&wait).observeStopped;
        CHECK(stopped);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).gaps==1);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::Silence);
    }
    // Extension change cuts outputs.
    {
        Sim s;
        s.goodFor(1100);
        startVibration(s);
        ConnectionRead nunchuk=goodRead(1);
        s.frame[1].sample.kind=Kind::Nunchuk;
        s.frame[1].sample.extension=1;
        StepResult sr=s.step(16,&nunchuk);
        CHECK(sr.observeStopped);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::ExtensionChange);
        CHECK(s.countEvents(ConnectionEventType::ExtensionChange)==1);
    }
    // Pro cuts outputs, shows Other controller, never counts a reconnect.
    {
        Sim s;
        s.goodFor(1100);
        startVibration(s);
        ConnectionRead pro=goodRead(31);
        s.frame[1].sample.kind=Kind::Pro;
        s.frame[1].sample.extension=31;
        StepResult sr=s.step(16,&pro);
        CHECK(sr.observeStopped);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.status()==ConnectionStatus::OtherController);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::OtherController);
        CHECK(s.c.totals().reconnects==0);
        CHECK(s.countEvents(ConnectionEventType::OtherController)==1);
    }
    // Loss cuts outputs.
    {
        Sim s;
        s.goodFor(1100);
        startVibration(s);
        ConnectionRead lost=waitRead(0);
        StepResult sr=s.step(16,&lost,nullptr,true);
        CHECK(sr.observeStopped);
        CHECK(!s.c.effectPhaseActive());
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==StopReason::Loss);
        CHECK(s.countEvents(ConnectionEventType::Loss)==1);
    }
    // Attribution across three phases: observation gap, vibration error,
    // sound absence/disconnect.
    {
        Sim s;
        s.goodFor(100);
        ConnectionRead wait=waitRead(0);
        for(int i=0;i<6;i++) s.step(50,&wait);
        CHECK(s.c.phaseTotals(ConnectionPhase::Observation).gaps==1);
        s.step(100,&s.read);
        // Make sure stability is restored, then start Vibration and error.
        s.goodFor(1300);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        auto up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartVibration);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        ConnectionRead err=errorRead(-9);
        s.step(16,&err);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).kpadErrors==1);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).stopReason==
              StopReason::ClearError);
        // Recover and start Sound after stability.
        s.step(16,&s.read);
        s.goodFor(1300);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        s.pressRaw(0,Right);
        s.releaseRaw(0);
        up=s.pressRaw(0,A);
        CHECK(up.action==ConnectionEffectAction::StartSound);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        s.releaseRaw(0);
        ConnectionRead gone=goodRead();
        gone.extension=253;
        StepResult sr=s.step(16,&gone);
        CHECK(sr.observeStopped);
        CHECK(s.c.phaseTotals(ConnectionPhase::Sound).stopReason==
              StopReason::Absence);
        const ConnectionProbe nc=probe(ProbeOutcome::NoController,-1);
        for(int i=0;i<6;i++) s.step(50,&gone,&nc);
        CHECK(s.c.phaseTotals(ConnectionPhase::Sound).disconnects==1);
        CHECK(s.c.phaseTotals(ConnectionPhase::Vibration).disconnects==0);
        CHECK(s.c.totals().disconnects==1);
    }
}

void testSummarySuspendAndControls() {
    Sim s;
    s.goodFor(1100);
    startVibration(s);
    // Stop monitoring and consult the summary with 1/X from the GamePad.
    auto up=s.pressRaw(0,X);
    CHECK(up.action==ConnectionEffectAction::StopEffect);
    CHECK(s.c.summaryShown() && !s.c.monitoring());
    CHECK(s.c.status()==ConnectionStatus::Stopped);
    CHECK(s.c.sessionStopReason()==StopReason::User);
    s.releaseRaw(0);
    const int savedEvents=s.c.eventCount();
    // New session asks for confirmation, refuses without a Wiimote reading,
    // then resets to passive observation with a good reading on this channel.
    up=s.pressRaw(0,A);
    CHECK(s.c.confirmPending());
    s.releaseRaw(0);
    ConnectionRead wait=waitRead(0);
    s.read=wait;
    s.frame[1]={Read::Wait,{}};
    up=s.pressRaw(0,A);
    CHECK(up.noticeNeedWiimote && s.c.noticeNeedWiimote());
    CHECK(s.c.summaryShown() && !s.c.monitoring());
    s.releaseRaw(0);
    // Use a good Wiimote reading and confirm.
    s.read=goodRead();
    s.frame[1]={Read::Good,{}};
    s.frame[1].sample.kind=Kind::Remote;
    s.frame[1].sample.extension=0;
    up=s.pressRaw(0,A); // opens confirmation again
    CHECK(s.c.confirmPending());
    s.releaseRaw(0);
    up=s.pressRaw(0,A); // confirms
    CHECK(up.newSessionStarted);
    CHECK(s.c.monitoring() && !s.c.summaryShown());
    CHECK(s.c.selectedMode()==ConnectionMode::Observation);
    CHECK(s.c.elapsedMs()==0);
    CHECK(s.c.eventCount()<savedEvents+2);
    CHECK(s.c.totals().monitoredMs==0);
    s.releaseRaw(0);
    // Leave keeps the stopped summary in RAM and reopens it even on another
    // channel, showing stored and next channels.
    s.goodFor(100);
    up=s.pressRaw(0,X);
    CHECK(s.c.summaryShown());
    s.releaseRaw(0);
    const int channelBefore=s.c.summaryChannel();
    const auto totalsBefore=s.c.totals();
    s.c.leave(s.rawNow);
    CHECK(!s.c.summaryShown() && s.c.hasSummary());
    s.c.open(2,s.rawNow,nullptr);
    s.nextChannel=2;
    CHECK(s.c.summaryShown() && s.c.hasSummary());
    CHECK(s.c.summaryChannel()==channelBefore);
    CHECK(s.c.nextChannel()==2);
    CHECK(s.c.totals().monitoredMs==totalsBefore.monitoredMs);
    // Export request via Y is available on the summary and gated after success.
    s.frame[0].sample.buttons=0; s.step(16);
    auto y=s.pressRaw(0,Y);
    CHECK(y.exportRequested);
    s.releaseRaw(0);
    // Failed export keeps the summary and permits retry.
    s.c.reportExport(false,"","write failed");
    CHECK(!s.c.exportSucceeded() && !s.c.exportError().empty());
    y=s.pressRaw(0,Y);
    CHECK(y.exportRequested);
    s.releaseRaw(0);
    s.c.reportExport(true,"sd:/wiiu/gamepad-tester/connection-0001.csv","");
    CHECK(s.c.exportSucceeded());
    y=s.pressRaw(0,Y);
    CHECK(!y.exportRequested);
    s.releaseRaw(0);
    // New session on another channel requires a good Wiimote reading and
    // clears the previous summary once confirmed.
    s.c.open(2,s.rawNow,nullptr);
    s.nextChannel=2;
    CHECK(s.c.summaryShown());
    s.frame[0].sample.buttons=0; s.step(16);
    s.pressRaw(0,A); s.releaseRaw(0); // opens confirmation
    CHECK(s.c.confirmPending());
    s.frame[1]={Read::Lost,{}};
    s.read=wait;
    up=s.pressRaw(0,A); // confirm: no Wiimote on channel 2
    CHECK(up.noticeNeedWiimote && s.c.summaryShown());
    s.releaseRaw(0);
    s.frame[1]={Read::Good,{}};
    s.frame[1].sample.kind=Kind::Remote;
    s.frame[1].sample.extension=0;
    s.read=goodRead();
    s.pressRaw(0,A); s.releaseRaw(0); // confirm prompt
    up=s.pressRaw(0,A); // confirm
    CHECK(up.newSessionStarted && s.c.monitoring());
    CHECK(s.c.summaryChannel()==2 && !s.c.hasSummary());
    s.releaseRaw(0);

    // HOME suspend freezes the summary and does not count suspended time.
    Sim h;
    h.goodFor(1100);
    startVibration(h);
    h.c.suspend(h.rawNow,StopReason::Home);
    CHECK(!h.c.monitoring() && h.c.summaryShown() && h.c.hasSummary());
    CHECK(!h.c.effectPhaseActive());
    CHECK(h.c.phaseTotals(ConnectionPhase::Vibration).stopReason==StopReason::Home);
    const uint64_t elapsedAtHome=h.c.elapsedMs();
    const auto totalsAtHome=h.c.totals();
    const int eventsAtHome=h.c.eventCount();
    h.rawNow+=10000;
    h.c.resume(h.rawNow);
    h.c.restoreSummary(h.rawNow,1);
    CHECK(h.c.summaryShown() && !h.c.monitoring());
    CHECK(h.c.elapsedMs()==elapsedAtHome);
    CHECK(h.c.totals().gaps==totalsAtHome.gaps);
    CHECK(h.c.totals().disconnects==totalsAtHome.disconnects);
    CHECK(h.c.eventCount()==eventsAtHome);
    // Keys are rearmed after resume: held A does not confirm.
    h.frame[0].sample.buttons=A;
    h.step(16);
    CHECK(!h.c.confirmPending());
    for(int i=0;i<4;i++) h.step(16);
    CHECK(!h.c.confirmPending());
    h.frame[0].sample.buttons=0;
    h.step(16);
    CHECK(h.c.elapsedMs()==elapsedAtHome);
    h.read=goodRead();
    h.frame[0].sample.buttons=A;
    h.step(16);
    CHECK(h.c.confirmPending());
    h.frame[0].sample.buttons=0;
}

void testInputsRearmAndTouch() {
    {
        Sim s;
        const auto pr=probe(ProbeOutcome::Present,0);
        s.step(50,nullptr,&pr);
        s.goodFor(1050);
        const auto snap=s.c.snapshotAt(s.c.snapshotCount()-1);
        CHECK(snap.hasProbeError && snap.probeError==0);
        s.press(0,X);
        CHECK(s.c.summaryShown());
        s.frame[1].result=Read::Wait;
        for(int i=0;i<6;i++) s.step(50);
        s.frame[1].result=Read::Good;
        s.frame[1].sample.buttons=One|Two;
        CHECK(!s.step().update.exportRequested);
        s.releaseRaw(1);
        CHECK(s.pressRaw(1,Two).exportRequested);
    }
    // Held buttons never repeat; extension buttons never command.
    {
        Sim s;
        s.goodFor(1100);
        s.frame[0].sample.buttons=0;
        s.step(16); // establish released state
        s.frame[0].sample.buttons=Right;
        s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Vibration);
        for(int i=0;i<5;i++) s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Vibration); // no repeat on hold
        s.frame[0].sample.buttons=0;
        s.step(16);
        s.frame[0].sample.buttons=Right;
        s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Sound);
        s.frame[0].sample.buttons=0;
        s.step(16);
        // Extension bits never command the remote.
        s.frame[1].sample.extra=A|Left|Right|One|Two;
        s.frame[1].sample.buttons=0;
        for(int i=0;i<4;i++) s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Sound);
        CHECK(s.c.monitoring());
    }
    // Touch start selects a mode and starts once; holding never repeats.
    {
        Sim s;
        s.goodFor(1100);
        Touch t;
        t.down=true; t.valid=true;
        t.x=(connModeX0[1]+connModeX1[1])/2;
        t.y=(connModeY0+connModeY1)/2;
        s.frame[0].sample.touch=t;
        s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Vibration);
        for(int i=0;i<4;i++) s.step(16);
        CHECK(s.c.selectedMode()==ConnectionMode::Vibration);
        t.down=false; s.frame[0].sample.touch=t; s.step(16);
        t.down=true; t.valid=true;
        t.x=(connPrimaryX0+connPrimaryX1)/2;
        t.y=(connButtonY0+connButtonY1)/2;
        s.frame[0].sample.touch=t;
        auto up=s.step(16).update;
        CHECK(up.action==ConnectionEffectAction::StartVibration);
        CHECK(s.c.effectResult(s.rawNow,true)==ConnectionEffectAction::None);
        for(int i=0;i<4;i++) {
            auto held=s.step(16).update;
            CHECK(!held.exitRequested);
        }
        // Held touch does not stop the phase either.
        CHECK(s.c.effectPhaseActive());
        t.down=false; s.frame[0].sample.touch=t; s.step(16);
        // Tap primary again stops.
        t.down=true; s.frame[0].sample.touch=t;
        up=s.step(16).update;
        CHECK(up.action==ConnectionEffectAction::StopEffect);
    }
    // Reconnect re-arms Wiimote keys including A and 1/2.
    {
        Sim s;
        s.goodFor(200);
        const ConnectionProbe nc=probe(ProbeOutcome::NoController,-1);
        ConnectionRead wait=waitRead(0);
        s.step(300,&wait,&nc);
        s.step(250,&wait,&nc);
        CHECK(s.c.confirmedDisconnected());
        // Reconnect with Wiimote A, 1 and 2 held: no command until release.
        s.frame[1].sample.buttons=A|One|Two;
        s.read=goodRead();
        auto rec=s.step(16,&s.read);
        (void)rec;
        CHECK(s.c.monitoring() && !s.c.summaryShown());
        for(int i=0;i<4;i++) s.step(16);
        CHECK(s.c.monitoring() && !s.c.summaryShown());
        s.frame[1].sample.buttons=0;
        s.step(16); // release observed
        s.frame[1].sample.buttons=One;
        s.step(16);
        CHECK(s.c.summaryShown());
        s.frame[1].sample.buttons=0;
    }
    // Summary controls stay available on the GamePad with the Wiimote lost.
    {
        Sim s;
        s.goodFor(200);
        s.frame[1]={Read::Wait,{}};
        s.read=waitRead(0);
        s.frame[0].sample.buttons=X;
        s.step(16);
        CHECK(s.c.summaryShown());
        s.frame[0].sample.buttons=0;
        s.step(16);
        s.frame[0].sample.buttons=A;
        s.step(16);
        CHECK(s.c.confirmPending());
        s.frame[0].sample.buttons=0;
    }
}

void testHistorySaturation() {
    Sim s;
    // 70 seconds of quiet good reads: snapshots cap at 60 without touching
    // the event ring.
    s.goodFor(70000,100);
    CHECK(s.c.snapshotCount()==connectionSnapshotCapacity);
    const int eventsBefore=s.c.eventCount();
    CHECK(eventsBefore<10);
    CHECK(s.c.evictedEvents()==0);
    const uint64_t firstSnapshotTime=s.c.snapshotAt(0).timeMs;
    // Generate more than 512 events by toggling the battery value each frame.
    ConnectionRead a=goodRead(0,1,true);
    ConnectionRead b=goodRead(0,2,true);
    for(int i=0;i<600;i++) s.step(1,(i%2)?&b:&a);
    CHECK(s.c.eventCount()==connectionEventCapacity);
    CHECK(s.c.totalEvents()>connectionEventCapacity);
    CHECK(s.c.evictedEvents()==s.c.totalEvents()-connectionEventCapacity);
    // Snapshots were not evicted by events and did not evict events.
    CHECK(s.c.snapshotCount()==connectionSnapshotCapacity);
    CHECK(s.c.snapshotAt(0).timeMs==firstSnapshotTime);
    // Generate 60 more snapshots: event ring keeps its size and evicted count.
    const uint64_t evictedBefore=s.c.evictedEvents();
    const int eventsSize=s.c.eventCount();
    const uint64_t timeBefore=s.c.lastFrame().timeMs;
    s.goodFor(61000,100);
    CHECK(s.c.snapshotCount()==connectionSnapshotCapacity);
    CHECK(s.c.eventCount()==eventsSize);
    CHECK(s.c.evictedEvents()==evictedBefore);
    CHECK(s.c.lastFrame().timeMs>timeBefore);
}

struct FakeFs {
    std::string root="/vol/sd";
    std::map<std::string,std::string> files;
    std::set<std::string> dirs;
    bool alreadyMounted=false;
    bool mountFail=false;
    bool mkdirFail=false;
    int mountCount=0, unmountCount=0, writeCount=0, removeCount=0;
    std::string lastRemoved;
    enum class Mode { Ok, FailBefore, FailIncomplete, ExistsOnce } mode=Mode::Ok;
    std::map<std::string,std::string> forcedExists;
};

bool fakeEnsureMounted(void* ctx,bool& mountedByUs) {
    auto& fs=*static_cast<FakeFs*>(ctx);
    mountedByUs=false;
    if(fs.alreadyMounted) return true;
    if(fs.mountFail) return false;
    fs.mountCount++;
    mountedByUs=true;
    return true;
}
const char* fakeMountPath(void* ctx) {
    return static_cast<FakeFs*>(ctx)->root.c_str();
}
bool fakeExists(void* ctx,const std::string& path) {
    auto& fs=*static_cast<FakeFs*>(ctx);
    return fs.files.count(path)||fs.dirs.count(path)||fs.forcedExists.count(path);
}
bool fakeMakeDir(void* ctx,const std::string& path) {
    auto& fs=*static_cast<FakeFs*>(ctx);
    if(fs.mkdirFail) return false;
    fs.dirs.insert(path);
    return true;
}
ConnectionController::CsvFileSystem::WriteResult fakeWriteNew(void* ctx,
        const std::string& path,const std::string& data,bool& incomplete) {
    auto& fs=*static_cast<FakeFs*>(ctx);
    incomplete=false;
    if(fs.forcedExists.count(path)) return ConnectionController::CsvFileSystem::WriteResult::Exists;
    if(fs.files.count(path)) return ConnectionController::CsvFileSystem::WriteResult::Exists;
    if(fs.mode==FakeFs::Mode::ExistsOnce) return ConnectionController::CsvFileSystem::WriteResult::Exists;
    fs.writeCount++;
    if(fs.mode==FakeFs::Mode::FailBefore) return ConnectionController::CsvFileSystem::WriteResult::Error;
    if(fs.mode==FakeFs::Mode::FailIncomplete) {
        fs.files[path]=data.substr(0,data.size()/2);
        incomplete=true;
        return ConnectionController::CsvFileSystem::WriteResult::Error;
    }
    fs.files[path]=data;
    return ConnectionController::CsvFileSystem::WriteResult::Created;
}
bool fakeRemove(void* ctx,const std::string& path) {
    auto& fs=*static_cast<FakeFs*>(ctx);
    fs.removeCount++;
    fs.lastRemoved=path;
    fs.files.erase(path);
    return true;
}
void fakeUnmount(void* ctx) {
    static_cast<FakeFs*>(ctx)->unmountCount++;
}
ConnectionController::CsvFileSystem makeFakeFs(FakeFs& fs) {
    ConnectionController::CsvFileSystem out;
    out.context=&fs;
    out.ensureMounted=&fakeEnsureMounted;
    out.mountPath=&fakeMountPath;
    out.exists=&fakeExists;
    out.makeDirectory=&fakeMakeDir;
    out.writeNewFile=&fakeWriteNew;
    out.removeFile=&fakeRemove;
    out.unmount=&fakeUnmount;
    return out;
}

void testSdkCodesAndIncidentPhase() {
    // The same numeric value has different meanings in KPAD and WPAD.
    Sim s;
    s.goodFor(1100);
    startVibration(s);
    auto idle=waitRead(-1);
    CHECK(!s.step(16,&idle).observeStopped);
    CHECK(s.c.effectPhaseActive() && s.c.totals().waits==1);
    CHECK(s.countEvents(ConnectionEventType::Absence)==0);
    auto missing=errorRead(-2);
    missing.samples=0;
    CHECK(s.step(20,&missing,nullptr,true).observeStopped);
    CHECK(s.c.totals().kpadErrors==1 && !s.c.lastFrame().hasWpadError);
    auto nc=probe(ProbeOutcome::NoController,-1);
    auto unknown=probe(ProbeOutcome::Indeterminate,-3);
    s.step(230,&missing,&nc,true);
    s.step(250,&missing,&unknown,true);
    s.step(250,&missing,&nc,true);
    CHECK(s.c.totals().disconnects==0);
    s.step(250,&missing,&nc,true);
    CHECK(s.c.totals().disconnects==1);
    s.step(30);
    CHECK(s.c.lastFrame().readGapMs==1046);
    const auto& vib=s.c.phaseTotals(ConnectionPhase::Vibration);
    CHECK(vib.gaps==1 && vib.disconnects==1 && vib.reconnects==1);
    CHECK(s.c.phaseTotals(ConnectionPhase::Observation).disconnects==0);
    CHECK(!s.c.lastFrame().hasProbeError);
    auto w=errorRead(0,-1,true);
    w.noControllerSignal=true;
    s.step(16,&w);
    CHECK(s.c.totals().wpadErrors==1);
    auto count=s.countEvents(ConnectionEventType::Error);
    s.step(16,&idle);
    CHECK(s.countEvents(ConnectionEventType::Error)==count);
    CHECK(!s.c.lastFrame().hasWpadError);
    auto invalid=errorRead(0,-4,true);
    s.step(16,&invalid);
    CHECK(s.c.totals().wpadErrors==2);
    s.step(16);
    CHECK(s.findLast(ConnectionEventType::Error).record.result==ConnectionResult::Recover);
    // One frame cannot both open and accept the reset confirmation.
    s.pressRaw(0,X);
    s.releaseRaw(0);
    s.frame[0].sample.touch={true,true,710,450};
    s.frame[0].sample.buttons=A;
    s.step(16);
    CHECK(s.c.summaryShown() && s.c.confirmPending());
    s.c.leave(s.rawNow);
    s.c.open(1,s.rawNow);
    CHECK(!s.c.confirmPending());
}

void testLayoutBounds() {
    CHECK(connModeY0>connHeaderY1 && connModeY1<connContentY0);
    for(int i=0;i<connectionModeCount;i++) {
        CHECK(connModeX0[i]>=16 && connModeX1[i]<=838);
        if(i) CHECK(connModeX0[i]>connModeX1[i-1]);
    }
    CHECK(connBackX0==0 && connBackX1<connSecondaryX0);
    CHECK(connPrimaryX0<connPrimaryX1 && connSecondaryX1<connPrimaryX0);
    CHECK(connSecondaryX1<=838);
    CHECK(connButtonY0>connContentY1 && connButtonY1<480);
    CHECK(connFooterHintY<connButtonY0);
}

void testCsvExport() {
    CHECK(connectionCsvHeader()=="format,app_version,kind,time_ms,channel,event,"
        "phase,extension,battery_raw,battery_valid,last_level,level_age_ms,"
        "samples,kpad_error,wpad_error,probe_error,frame_gap_ms,read_gap_ms,"
        "duration_ms,effect,result,waits,kpad_errors,wpad_errors,gaps,"
        "disconnects,reconnects,evicted,stop_reason");
    CHECK(connectionCsvEscape("a,b")=="\"a,b\"");
    CHECK(connectionCsvEscape("a\"b")=="\"a\"\"b\"");
    CHECK(connectionCsvEscape("plain")=="plain");

    // Build a session with events, a silence, an error, a battery change, an
    // effect and summary, then inspect the CSV.
    Sim s;
    s.goodFor(1100);
    ConnectionRead bad=errorRead(-9);
    s.step(16,&bad);
    s.step(16,&s.read);
    s.goodFor(1100);
    startVibration(s);
    auto up=s.pressRaw(0,X);
    CHECK(up.action==ConnectionEffectAction::StopEffect);
    s.releaseRaw(0);
    CHECK(s.c.summaryShown());
    const std::string csv=s.c.buildCsv("1.0.0");
    CHECK(csv.find('\r')==std::string::npos);
    CHECK(!csv.empty() && csv.back()=='\n');
    const auto lines=splitLines(csv);
    CHECK(lines.size()>=5);
    CHECK(lines.front()==connectionCsvHeader());
    for(const auto& line:lines) CHECK(fieldCount(line)==29);
    // Event and sample rows merged chronologically before the four summary rows.
    int summaryStart=static_cast<int>(lines.size());
    for(std::size_t i=1;i<lines.size();i++)
        if(fieldAt(lines[i],2)=="summary") { summaryStart=static_cast<int>(i); break; }
    for(int i=1;i<summaryStart;i++) {
        const std::string kind=fieldAt(lines[i],2);
        CHECK(kind=="event" || kind=="sample");
        if(i>1) {
            const uint64_t prev=std::stoull(fieldAt(lines[i-1],3));
            const uint64_t cur=std::stoull(fieldAt(lines[i],3));
            CHECK(cur>=prev);
        }
        CHECK(fieldAt(lines[i],4)=="1");
    }
    CHECK(summaryStart+4==static_cast<int>(lines.size()));
    CHECK(fieldAt(lines[summaryStart],6)=="observation");
    CHECK(fieldAt(lines[summaryStart+1],6)=="vibration");
    CHECK(fieldAt(lines[summaryStart+2],6)=="sound");
    CHECK(fieldAt(lines[summaryStart+2],28).empty());
    CHECK(fieldAt(lines[summaryStart+3],6)=="all");
    CHECK(fieldAt(lines[summaryStart+3],28)=="user");
    CHECK(fieldAt(lines[summaryStart+3],27)==std::to_string(s.c.evictedEvents()));
    CHECK(fieldAt(lines[summaryStart+3],25)=="0");
    // Last effect instant is preserved in the summary row outside the ring.
    CHECK(s.c.totals().hasLastEffect);
    CHECK(fieldAt(lines[summaryStart+3],3)==std::to_string(s.c.totals().lastEffectTimeMs));
    // Signed error code and absent values are distinct.
    bool sawSigned=false, sawEmpty=false;
    for(std::size_t i=1;i<lines.size();i++) {
        if(fieldAt(lines[i],2)!="event") continue;
        if(fieldAt(lines[i],13)=="-9") sawSigned=true;
        if(fieldAt(lines[i],5)=="error" && fieldAt(lines[i],14).empty())
            sawEmpty=true;
    }
    CHECK(sawSigned && sawEmpty);

    // Export success: creates only the application folder, mounts/unmounts.
    {
        FakeFs fs;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"h\n1\n");
        CHECK(r.ok && r.displayPath=="sd:/wiiu/gamepad-tester/connection-0001.csv");
        CHECK(fs.mountCount==1 && fs.unmountCount==1);
        CHECK(fs.dirs.count(fs.root+"/wiiu")==1);
        CHECK(fs.dirs.count(fs.root+"/wiiu/gamepad-tester")==1);
        CHECK(fs.files[fs.root+"/wiiu/gamepad-tester/connection-0001.csv"]=="h\n1\n");
        CHECK(fs.removeCount==0);
    }
    // Already mounted: never unmount what the app did not mount.
    {
        FakeFs fs;
        fs.alreadyMounted=true;
        fs.dirs.insert(fs.root+"/wiiu");
        fs.dirs.insert(fs.root+"/wiiu/gamepad-tester");
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"x");
        CHECK(r.ok && fs.mountCount==0 && fs.unmountCount==0);
    }
    // Existing names are skipped, never overwritten.
    {
        FakeFs fs;
        fs.dirs.insert(fs.root+"/wiiu");
        fs.dirs.insert(fs.root+"/wiiu/gamepad-tester");
        fs.files[fs.root+"/wiiu/gamepad-tester/connection-0001.csv"]="old1";
        fs.files[fs.root+"/wiiu/gamepad-tester/connection-0002.csv"]="old2";
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"new");
        CHECK(r.ok && r.displayPath=="sd:/wiiu/gamepad-tester/connection-0003.csv");
        CHECK(fs.files[fs.root+"/wiiu/gamepad-tester/connection-0001.csv"]=="old1");
        CHECK(fs.files[fs.root+"/wiiu/gamepad-tester/connection-0002.csv"]=="old2");
        CHECK(fs.files[fs.root+"/wiiu/gamepad-tester/connection-0003.csv"]=="new");
    }
    // All 9999 names taken: exhaustion reported, nothing overwritten.
    {
        FakeFs fs;
        fs.dirs.insert(fs.root+"/wiiu");
        fs.dirs.insert(fs.root+"/wiiu/gamepad-tester");
        for(int n=1;n<=9999;n++) {
            char name[40];
            std::snprintf(name,sizeof name,"connection-%04d.csv",n);
            fs.forcedExists[fs.root+"/wiiu/gamepad-tester/"+name]="keep";
        }
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"new");
        CHECK(!r.ok && r.exhausted && !r.error.empty());
        CHECK(fs.writeCount==0 && fs.unmountCount==1);
    }
    // Mount failure.
    {
        FakeFs fs;
        fs.mountFail=true;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"x");
        CHECK(!r.ok && !r.exhausted && fs.writeCount==0 && fs.unmountCount==0);
    }
    // Folder creation failure still unmounts a mount made by this call.
    {
        FakeFs fs;
        fs.mkdirFail=true;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"x");
        CHECK(!r.ok && fs.mountCount==1 && fs.unmountCount==1 && fs.writeCount==0);
    }
    // Write failure before creation: no delete.
    {
        FakeFs fs;
        fs.mode=FakeFs::Mode::FailBefore;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"x");
        CHECK(!r.ok && fs.removeCount==0 && fs.unmountCount==1);
    }
    // Incomplete write: only the partial file created by this export is removed.
    {
        FakeFs fs;
        fs.mode=FakeFs::Mode::FailIncomplete;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"complete");
        CHECK(!r.ok && fs.removeCount==1);
        CHECK(fs.lastRemoved==fs.root+"/wiiu/gamepad-tester/connection-0001.csv");
        CHECK(fs.files.empty());
        // Retry succeeds with 0001 again.
        fs.mode=FakeFs::Mode::Ok;
        const auto retry=ConnectionController::exportCsv(sys,"complete");
        CHECK(retry.ok && retry.displayPath=="sd:/wiiu/gamepad-tester/connection-0001.csv");
    }
    // Race on the file name: Exists is skipped.
    {
        FakeFs fs;
        fs.mode=FakeFs::Mode::ExistsOnce;
        auto sys=makeFakeFs(fs);
        const auto r=ConnectionController::exportCsv(sys,"x");
        CHECK(!r.ok && r.exhausted);
    }
}

} // namespace

static void finishes() {
    FakeFs f;
    auto fs=makeFakeFs(f);
    fs.read=[](void* ctx,const std::string& path,std::string& data){
        auto& files=static_cast<FakeFs*>(ctx)->files;
        if(!files.count(path)) return false;
        data=files[path]; return true;
    };
    Finish finish;
    finish.load(fs);
    CHECK(finish.wiiu && !finish.wii && f.unmountCount==1);
    auto path=f.root+"/wiiu/gamepad-tester/colors.txt";
    for(auto invalid:{"wiiu=white","wiiu=red\nwii=black\n","wiiu=white\n"}) {
        f.files[path]=invalid;
        finish.load(fs);
        CHECK(finish.bits()==1);
    }
    f.files[path]=std::string(257,'x');
    finish.load(fs);
    CHECK(finish.bits()==1);
    finish.toggle(true,0);
    finish.toggle(true,9);
    finish.save(fs,1200,false,false);
    CHECK(!f.writeCount);
    finish.toggle(false,1200);
    finish.save(fs,2199,true,false);
    finish.save(fs,2200,false,true);
    CHECK(!f.writeCount);
    finish.save(fs,2200,true,false);
    CHECK(f.writeCount==1 && f.files[path]=="wiiu=black\nwii=black\n");
    finish.load(fs);
    CHECK(finish.wii && finish.wiiu);
    f.alreadyMounted=true;
    f.mode=FakeFs::Mode::FailIncomplete;
    int count=f.unmountCount;
    finish.toggle(true,2500);
    finish.save(fs,2510,false,false);
    CHECK(!f.files.count(path) && count==f.unmountCount);
    f.mode=FakeFs::Mode::Ok;
    CHECK(ConnectionController::exportCsv(fs,"ok").ok);
}

int main() {
    finishes();
    testWaitsAndErrors();
    testSilenceAndLoopDelay();
    testDisconnectProbeProAndAbsence();
    testBatteryZeroAndUnknown();
    testRefusalsAndEffects();
    testCutsAndAttribution();
    testSummarySuspendAndControls();
    testInputsRearmAndTouch();
    testHistorySaturation();
    testSdkCodesAndIncidentPhase();
    testLayoutBounds();
    testCsvExport();
    std::printf("Connection: tous les tests hôte passent.\n");
    return 0;
}
