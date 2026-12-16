#include "app.hpp"
using namespace testpad;
using namespace testpad::diag;

namespace {
constexpr uint64_t gameCubeExpiryMs=250;
using GcPorts=std::array<GcPort,gcPorts>;

Input gamePad(const Readings& in,Hardware& hardware,uint64_t now) {
    const auto& v=in.pad;
    int n=in.count,error=in.error;
    Input input{classify(n,error),{}};
    if(input.result!=Read::Good) return input;
    hardware.captureGamePad(v,now);
    auto& s=input.sample;
    s=decode(Kind::GamePad,v.hold);
    s.left={v.leftStick.x,v.leftStick.y};
    s.right={v.rightStick.x,v.rightStick.y};
    if(v.tpNormal.touched) {
        s.touch.down=true;
        if(v.tpNormal.validity==VPAD_VALID) {
            const auto& t=v.tpNormal;
            s.touch={true,t.validity==VPAD_VALID && t.x<854 && t.y<480,t.x,t.y};
        }
    }
    return input;
}

Input channel(const Readings& in,int index,Hardware& hardware,uint64_t now,diag::ConnectionRead& raw) {
    const auto& k=in.channels[index];
    int n=in.counts[index],error=in.errors[index];
    raw=diag::ConnectionRead{};
    raw.sampled=true;
    raw.samples=n;
    raw.kpadError=static_cast<int>(error);
    raw.hasWpadError=n>0;
    raw.wpadError=n>0?static_cast<int>(k.error):0;
    raw.hasExtension=n>0;
    raw.extension=n>0?static_cast<int>(k.extensionType):-1;
    raw.noControllerSignal=
        (n>0 && static_cast<int>(k.error)==static_cast<int>(WPAD_ERROR_NO_CONTROLLER));
    Input input{classify(n,error,k.error),{}};
    // Switching MotionPlus makes the remote reconnect its accessory. On the
    // console it then reads as absent or bare several times, for up to half a
    // second. Hardware tells how long such a reading may be set aside.
    if(input.result!=Read::Good || family(k.extensionType)!=family(hardware.pad(index+1).extensionType)) {
        const Read kept=hardware.holdReading(index+1,now);
        if(kept==Read::Hold || (kept==Read::Lost && input.result==Read::Wait)) return {kept,{}};
    }
    if(input.result!=Read::Good) return input;
    hardware.captureKPad(index+1,k,now);
    // Battery status is copied here, before main invalidates lost sources and
    // before Hardware::tick() expires the cached battery.
    const auto battery=hardware.battery(index+1);
    raw.batteryKnown=battery.connected;
    raw.batteryRaw=battery.level;
    raw.batteryValid=battery.connected && battery.levelValid;
    auto& s=input.sample;
    Kind kind=family(k.extensionType);
    if(kind==Kind::Offline) return {Read::Lost,{}};
    if(kind==Kind::Nunchuk) {
        s=decode(kind,k.hold,k.nunchuk.hold);
        s.left={k.nunchuk.stick.x,k.nunchuk.stick.y};
    } else if(kind==Kind::Classic) {
        s=decode(kind,k.hold,k.classic.hold);
        s.left={k.classic.leftStick.x,k.classic.leftStick.y};
        s.right={k.classic.rightStick.x,k.classic.rightStick.y};
        s.l=k.classic.leftTrigger;
        s.r=k.classic.rightTrigger;
    } else if(kind==Kind::Pro) {
        s=decode(kind,0,k.pro.hold);
        s.left={k.pro.leftStick.x,k.pro.leftStick.y};
        s.right={k.pro.rightStick.x,k.pro.rightStick.y};
    } else s=decode(kind,k.hold);
    s.extension=k.extensionType;
    return input;
}

void stopSourceEffects(Hardware& hardware,int source) {
    if(source>=gcSource0 && source<gcSource0+4) {
        hardware.stopGameCubeVibration(source-gcSource0);
    } else if(source>=0 && source<=4) {
        hardware.stopVibration(source);
        if(source>=1) hardware.stopSpeaker(source);
    }
}
}


void App::start(uint64_t now) {
    hardware.init();
    monitor.resume(now);
    session.reset();
}
void App::suspend(uint64_t now) {
    if(session.page==diag::Page::Connection) {
        connection.suspend(now,diag::StopReason::Home);
        connectionRestore=true;
        connectionRestoreChannel=session.source>=1 && session.source<=4?
            session.source:connection.summaryChannel();
    }
    effectSource=-1;
    hardware.suspend();
    if(session.page!=diag::Page::Live && !connectionRestore)
        pendingRestore=true;
    session.reset();
    haveGcSequence=false;
    currentPorts=Ports{};
    monitor.resume(now);
}

void App::resume(uint64_t now) {
    hardware.resume(now);
    monitor.resume(now);
    connection.resume(now);
    if(connectionRestore) {
        session.restoreConnection(connectionRestoreChannel);
        session.contact.change(now);
        connection.restoreSummary(now,connectionRestoreChannel);
        connectionRestore=false;
        pendingRestore=false;
    }
}

bool App::update(uint64_t now,const Readings& in) {
    bool exportRequested=false;
    const diag::Page pageBefore=session.page;
    Frame frame;
    diag::SensorFrame sensors{};
    // An accepted reading or tick may end the switch on the very frame that
    // brings the new mode, so note it before both.
    for(int i=1;i<=4;i++) sensors[i].modeTransition=hardware.motionPlusSwitching(i);
    std::array<diag::ConnectionRead,5> rawReads{};
    frame[0]=gamePad(in,hardware,now);
    for(int i=0;i<4;i++) frame[i+1]=channel(in,i,hardware,now,rawReads[static_cast<size_t>(i+1)]);
    if(pageBefore==diag::Page::Connection && connection.monitoring()) {
        const int chan=session.source;
        if(chan>=1 && chan<=4) {
            diag::ConnectionProbe probe{};
            const diag::ConnectionProbe* probePtr=nullptr;
            if(connection.probeDue(now)) {
                const int probeRaw=in.probe;
                probe.raw=probeRaw;
                if(probeRaw==static_cast<int>(WPAD_ERROR_NO_CONTROLLER))
                    probe.outcome=diag::ProbeOutcome::NoController;
                else if(probeRaw==static_cast<int>(WPAD_ERROR_NOT_READY))
                    probe.outcome=diag::ProbeOutcome::NotReady;
                else if(probeRaw==0)
                    probe.outcome=diag::ProbeOutcome::Present;
                else
                    probe.outcome=diag::ProbeOutcome::Indeterminate;
                probePtr=&probe;
            }
            if(connection.observe(now,chan,
                   rawReads[static_cast<size_t>(chan)],
                   frame[chan].result==Read::Lost,probePtr)) {
                stopSourceEffects(hardware,chan);
            }
        }
    }
    for(int i=0;i<5;i++)
        if(frame[i].result==Read::Lost && monitor.pads[i].supported())
            hardware.invalidateSource(i);
    for(int i=1;i<=4;i++)
        sensors[i].modeTransition=sensors[i].modeTransition || hardware.sensorRestoring(i) ||
            hardware.motionPlusSwitching(i) || hardware.selectedSensor(i)==SensorKind::MotionPlus;
    hardware.tick(now);
    auto motion=[](SensorSample& dst,bool valid,const Mat3f& d,Vec3f g,Vec3f a) {
        dst.directionValid=valid;
        for(int i=0;i<3;i++) for(int j=0;j<3;j++) dst.direction.m[i][j]=d.m[i][j];
        dst.gyro={g.x,g.y,g.z};
        dst.angle={a.x,a.y,a.z};
    };
    auto gp=hardware.gamePad();
    sensors[0].valid=gp.valid;
    sensors[0].timestamp=gp.timestampMs;
    sensors[0].acc={gp.acc.x,gp.acc.y,gp.acc.z};
    motion(sensors[0],gp.valid,gp.direction,gp.gyro,gp.angle);
    for(int i=1;i<=4;i++) {
        const PadMeasurements p=hardware.pad(i);
        auto& dst=sensors[static_cast<size_t>(i)];
        dst.valid=p.valid;
        dst.blocked=hardware.sensorUnavailable(i);
        dst.restoring=hardware.sensorRestoring(i);
        motion(dst,p.valid && p.mplusValid,p.mplusDirection,p.mplusVel,p.mplusAngles);
        dst.timestamp=p.timestampMs;
        dst.acc={p.acc.x,p.acc.y,p.acc.z};
        // The Nunchuk acceleration comes from the same KPAD
        // read; no second hardware read.
        dst.nunchukAccValid=p.nunchukAccValid;
        dst.nunchukAcc={p.nunchukAcc.x,p.nunchukAcc.y,p.nunchukAcc.z};
        dst.pointerValid=p.pointerValid;
        dst.pointerX=p.pointer.x;
        dst.pointerY=p.pointer.y;
        switch(hardware.motionPlus(i).phase) {
        case SensorPhase::Idle: dst.mplsPhase=diag::MotionSensorPhase::Idle; break;
        case SensorPhase::Requested: dst.mplsPhase=diag::MotionSensorPhase::Requested; break;
        case SensorPhase::Confirmed: dst.mplsPhase=diag::MotionSensorPhase::Confirmed; break;
        case SensorPhase::Failed: dst.mplsPhase=diag::MotionSensorPhase::Failed; break;
        }
    }
    bool gcFresh=false;
    const auto snapshot=in.adapter;
    session.adapterStatus=int(snapshot.status);
    if(snapshot.available && snapshot.hasReport) {
        if(!haveGcSequence || snapshot.sequence!=lastGcSequence) {
            lastGcSequence=snapshot.sequence;
            haveGcSequence=true;
            gcReportTime=now;
            gcFresh=GcReport::decode(snapshot.report.data(),snapshot.report.size(),currentPorts);
            if(!gcFresh) currentPorts={};
        } else if(now-gcReportTime>=gameCubeExpiryMs) {
            currentPorts=Ports{};
        }
    } else {
        haveGcSequence=false;
        currentPorts=Ports{};
    }
    auto context=[&] {
        return int(session.page)*8+session.details*4+connection.summaryShown()*2+connection.confirmPending();
    };
    int previousContext=context();
    if(frame[0].result==Read::Good) {
        session.rawTouch=frame[0].sample.touch;
        frame[0].sample.touch=session.contact.filter(session.rawTouch,now);
    }
    const bool rawTouchDown=frame[0].result==Read::Good && frame[0].sample.touch.down;
    const bool wasLive=session.page==diag::Page::Live;
    const bool suppressMonitorTouch=!wasLive || monitorTouchBlocked;
    if(!wasLive && rawTouchDown) monitorTouchBlocked=true;
    if(frame[0].result==Read::Good && !rawTouchDown) monitorTouchBlocked=false;
    Frame monitorFrame=frame;
    if(suppressMonitorTouch) monitorFrame[0].sample.touch=Touch{};
    monitor.update(monitorFrame,now);
    if(wasLive) {
        savedLocked=monitor.locked;
        savedSelected=monitor.selected;
    }
    const int previousSource=session.source;
    const diag::Action action=session.update(monitor,frame,currentPorts,gcFresh,now,sensors);
    if(session.page!=diag::Page::Live && rawTouchDown) monitorTouchBlocked=true;
    if(frame[0].result==Read::Good && !rawTouchDown) monitorTouchBlocked=false;
    const bool gamePadAvailable=monitor.pads[0].supported();
    if(!gamePadAvailable) {
        savedLocked=false;
        session.contact={};
        session.rawTouch={};
    }
    if((!wasLive || pendingRestore) && session.page==diag::Page::Live) {
        if(gamePadAvailable && savedSelected>=0 && (savedLocked || monitor.pads[savedSelected].supported())) {
            monitor.locked=savedLocked;
            monitor.selected=savedSelected;
        }
        pendingRestore=false;
    }
    pulseAction=diag::Action::None;
    pulseSuccess=false;
    if(action!=diag::Action::None) {
        const int actionSource=session.source;
        bool success=false;
        switch(action) {
        case diag::Action::StartMotion:
            if(actionSource>=1 && actionSource<=4)
                success=hardware.selectSensor(actionSource,SensorKind::MotionPlus,now);
            break;
        case diag::Action::StartIR:
            if(actionSource>=1 && actionSource<=4)
                success=hardware.selectSensor(actionSource,SensorKind::Infrared,now);
            break;
        case diag::Action::Pulse:
            if(actionSource>=gcSource0 && actionSource<gcSource0+4)
                success=hardware.startGameCubeVibration(actionSource-gcSource0,now);
            else if(actionSource>=0 && actionSource<=4)
                success=hardware.startVibration(actionSource,now);
            break;
        case diag::Action::Play:
            if(actionSource>=1 && actionSource<=4)
                success=hardware.startSpeaker(actionSource,now);
            break;
        case diag::Action::Colour:
            finish.toggle(!actionSource || monitor.pads[actionSource].kind==Kind::Pro,now);
            success=true;
            break;
        case diag::Action::Stop: {
            if(previousSource>=1 && previousSource<=4)
                hardware.selectSensor(previousSource,SensorKind::None,now);
            stopSourceEffects(hardware,previousSource);
            success=true;
            break;
        }
        case diag::Action::None:
            break;
        }
        pulseAction=action;
        pulseSuccess=success;
    }
    if(effectSource>=0) {
        if(session.page!=effect || session.source!=effectSource) effectSource=-1;
        else {
            bool motor=effect==Page::Rumble;
            auto sound=motor?SpeakerStatus{}:hardware.speaker(effectSource);
            bool active=motor?(effectSource<5?hardware.vibrationActive(effectSource):
                (hardware.gameCubeVibrationMask()&(1<<(effectSource-5)))!=0):
                (sound.phase==SpeakerPhase::Playing || sound.phase==SpeakerPhase::Starting || sound.phase==SpeakerPhase::Stopping);
            if(!active) {
                session.finishEffect(effect,effectSource,true,motor?now-effectStart>=pulseMs:
                    sound.phase==SpeakerPhase::Done && sound.packetsSent>0);
                effectSource=-1;
            }
        }
    }
    if(pulseSuccess && (action==Action::Pulse || action==Action::Play)) {
        effectSource=session.source;
        effectStart=now;
        effect=session.page;
    }
    const bool observing=connection.monitoring();
    const bool connectionPage=session.page==diag::Page::Connection;
    if(pageBefore!=diag::Page::Connection && connectionPage) {
        const int chan=session.source;
        const diag::ConnectionRead emptyRead{};
        const diag::ConnectionRead& initial=chan>=1&&chan<=4?
            rawReads[static_cast<size_t>(chan)]:emptyRead;
        connection.open(chan,now,&initial);
    } else if(pageBefore==diag::Page::Connection && !connectionPage) {
        connection.leave(now);
        stopSourceEffects(hardware,previousSource);
    }
    if(connectionPage) {
        const int chan=session.source;
        diag::ConnectionHardware hwfb{};
        if(chan>=1 && chan<=4) {
            hwfb.sensorTransition=hardware.sensorRestoring(chan) || hardware.motionPlusSwitching(chan) ||
                hardware.selectedSensor(chan)!=SensorKind::None;
            hwfb.vibrationActive=hardware.vibrationActive(chan);
            const auto speaker=hardware.speaker(chan);
            hwfb.speakerActive=speaker.phase==SpeakerPhase::Starting ||
                speaker.phase==SpeakerPhase::Playing ||
                speaker.phase==SpeakerPhase::Stopping;
            hwfb.speakerFailed=speaker.phase==SpeakerPhase::Failed;
            hwfb.speakerError=speaker.error;
            hwfb.commandPending=speaker.phase==SpeakerPhase::Starting ||
                speaker.phase==SpeakerPhase::Stopping;
        }
        const diag::ConnectionRead emptyRead{};
        const diag::ConnectionRead& currentRead=chan>=1&&chan<=4?
            rawReads[static_cast<size_t>(chan)]:emptyRead;
        const diag::ConnectionEffectUpdate update=connection.update(
            now,chan,frame,hwfb,currentRead,
            chan>=1&&chan<=4 && frame[chan].result==Read::Lost);
        auto applyEffect=[&](diag::ConnectionEffectAction effectAction) {
            if(effectAction==diag::ConnectionEffectAction::None) return;
            if(effectAction==diag::ConnectionEffectAction::StopEffect) {
                if(chan>=1 && chan<=4) stopSourceEffects(hardware,chan);
                return;
            }
            bool ok=false;
            int32_t errorCode=0;
            if(chan>=1 && chan<=4) {
                if(effectAction==diag::ConnectionEffectAction::StartVibration) {
                    ok=hardware.startVibration(chan,now);
                } else if(effectAction==diag::ConnectionEffectAction::StartSound) {
                    ok=hardware.startSpeaker(chan,now);
                    errorCode=hardware.speaker(chan).error;
                }
            }
            const auto next=connection.effectResult(now,ok,errorCode);
            if(next==diag::ConnectionEffectAction::StopEffect && chan>=1 && chan<=4)
                stopSourceEffects(hardware,chan);
        };
        applyEffect(update.action);
        exportRequested=update.exportRequested;
        if(update.exitRequested) {
            connection.leave(now);
            if(chan>=1 && chan<=4) stopSourceEffects(hardware,chan);
            session.leaveConnection(monitor);
        }
    }
    if(connectionPage && !observing && connection.monitoring()) {
        measured=session.source;
        measuredGeneration=session.generation[measured];
    }
    if(observing && connectionPage && connection.summaryShown() && measured>=1 &&
       session.generation[measured]==measuredGeneration && monitor.pads[measured].supported() &&
       connection.sessionStopReason()==StopReason::User) session.done[measured]|=1<<4;
    if(context()!=previousContext) session.contact.change(now);
    if(session.page==Page::Live) session.feedGravity(monitor,sensors);
    return exportRequested;
}
