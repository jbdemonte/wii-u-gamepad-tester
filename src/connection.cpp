#include "finish.hpp"
#include "connection.hpp"
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

#ifdef CHECK_WUT
#include <padscore/kpad.h>
#include <padscore/wpad.h>
static_assert(KPAD_ERROR_NO_SAMPLES==-1,"KPAD_NO_SAMPLES");
static_assert(KPAD_ERROR_BUSY==-4,"KPAD_BUSY");
static_assert(WPAD_ERROR_NOT_READY==-2,"WPAD_NOT_READY");
static_assert(WPAD_ERROR_QUEUE_EMPTY==-7,"WPAD_QUEUE_EMPTY");
#endif

namespace testpad::diag {
namespace {
constexpr int kKpadNoSamples=-1;
constexpr int kKpadBusy=-4;
constexpr int kWpadNotReady=-2;
constexpr int kWpadQueueEmpty=-7;
constexpr int kDeviceNotFound=253;

bool kpadWaitCode(int code) {
    return code==kKpadNoSamples || code==kKpadBusy;
}
bool wpadWaitCode(int code) {
    return code==kWpadNotReady || code==kWpadQueueEmpty;
}
bool goodWiimoteRead(const ConnectionRead& read) {
    if(!read.sampled || read.samples!=1) return false;
    if(read.kpadError!=0) return false;
    if(!read.hasWpadError || read.wpadError!=0) return false;
    if(!read.hasExtension) return false;
    const Kind kind=family(read.extension);
    return kind==Kind::Remote || kind==Kind::Nunchuk || kind==Kind::Classic;
}

bool isWiimoteFamily(int extension) {
    const Kind kind=family(extension);
    return kind==Kind::Remote || kind==Kind::Nunchuk || kind==Kind::Classic;
}

bool inBox(int x,int y,int x0,int x1,int y0,int y1) {
    return x>=x0 && x<=x1 && y>=y0 && y<=y1;
}

ConnectionResult stopReasonResult(StopReason reason) {
    switch(reason) {
    case StopReason::None: return ConnectionResult::None;
    case StopReason::User: return ConnectionResult::User;
    case StopReason::Exit: return ConnectionResult::Exit;
    case StopReason::Home: return ConnectionResult::Home;
    case StopReason::Suspend: return ConnectionResult::Suspend;
    case StopReason::ClearError: return ConnectionResult::ClearError;
    case StopReason::Silence: return ConnectionResult::Silence;
    case StopReason::Absence: return ConnectionResult::Absence;
    case StopReason::Loss: return ConnectionResult::Loss;
    case StopReason::OtherController: return ConnectionResult::OtherController;
    case StopReason::ExtensionChange: return ConnectionResult::ExtensionChange;
    case StopReason::EffectFailure: return ConnectionResult::EffectFailure;
    case StopReason::Timeout: return ConnectionResult::Timeout;
    }
    return ConnectionResult::None;
}

ConnectionResult refusalResult(ConnectionMode mode, bool good, bool stableNow,
                               bool sensor, bool pending, bool cooldown,
                               bool hardwareActive) {
    (void)mode;
    if(!good) return ConnectionResult::NotFresh;
    if(!stableNow) return ConnectionResult::Unstable;
    if(sensor) return ConnectionResult::SensorTransition;
    if(pending || hardwareActive) return ConnectionResult::Pending;
    if(cooldown) return ConnectionResult::Cooldown;
    return ConnectionResult::Refused;
}

ConnectionRecord withEffect(ConnectionRecord record, EffectKind kind,
                            ConnectionResult result) {
    record.effect=kind;
    record.result=result;
    return record;
}
} // namespace

const char* connectionModeName(ConnectionMode mode) {
    switch(mode) {
    case ConnectionMode::Observation: return "observation";
    case ConnectionMode::Vibration: return "vibration";
    case ConnectionMode::Sound: return "sound";
    }
    return "observation";
}

const char* connectionStatusWordId(ConnectionStatus status) {
    switch(status) {
    case ConnectionStatus::Receiving: return "Receiving";
    case ConnectionStatus::Silence: return "Silence";
    case ConnectionStatus::Disconnected: return "Disconnected";
    case ConnectionStatus::Stopped: return "Stopped";
    case ConnectionStatus::OtherController: return "Other controller";
    }
    return "Silence";
}

const char* connectionEventName(ConnectionEventType type) {
    switch(type) {
    case ConnectionEventType::Error: return "error";
    case ConnectionEventType::SilenceStart: return "silence_start";
    case ConnectionEventType::SilenceEnd: return "silence_end";
    case ConnectionEventType::Absence: return "absence";
    case ConnectionEventType::Disconnect: return "disconnect";
    case ConnectionEventType::Reconnect: return "reconnect";
    case ConnectionEventType::OtherController: return "other_controller";
    case ConnectionEventType::ExtensionChange: return "extension_change";
    case ConnectionEventType::PhaseStart: return "phase_start";
    case ConnectionEventType::PhaseStop: return "phase_stop";
    case ConnectionEventType::Effect: return "effect";
    case ConnectionEventType::LoopGap: return "loop_gap";
    case ConnectionEventType::StartRefused: return "start_refused";
    case ConnectionEventType::Battery: return "battery";
    case ConnectionEventType::Suspend: return "suspend";
    case ConnectionEventType::Resume: return "resume";
    case ConnectionEventType::Stop: return "stop";
    case ConnectionEventType::Loss: return "loss";
    }
    return "error";
}

const char* connectionResultName(ConnectionResult result) {
    switch(result) {
    case ConnectionResult::None: return "";
    case ConnectionResult::Start: return "start";
    case ConnectionResult::Change: return "change";
    case ConnectionResult::Recover: return "recover";
    case ConnectionResult::Requested: return "requested";
    case ConnectionResult::Accepted: return "accepted";
    case ConnectionResult::Failed: return "failed";
    case ConnectionResult::Done: return "done";
    case ConnectionResult::Stopped: return "stopped";
    case ConnectionResult::Skipped: return "skipped";
    case ConnectionResult::Refused: return "refused";
    case ConnectionResult::Timeout: return "timeout";
    case ConnectionResult::User: return "user";
    case ConnectionResult::Exit: return "exit";
    case ConnectionResult::Home: return "home";
    case ConnectionResult::Suspend: return "suspend";
    case ConnectionResult::ClearError: return "clear_error";
    case ConnectionResult::Silence: return "silence";
    case ConnectionResult::Absence: return "absence";
    case ConnectionResult::Disconnect: return "disconnect";
    case ConnectionResult::OtherController: return "other_controller";
    case ConnectionResult::ExtensionChange: return "extension_change";
    case ConnectionResult::Loss: return "loss";
    case ConnectionResult::EffectFailure: return "effect_failure";
    case ConnectionResult::NotFresh: return "not_fresh";
    case ConnectionResult::Unstable: return "unstable";
    case ConnectionResult::SensorTransition: return "sensor_transition";
    case ConnectionResult::Pending: return "pending";
    case ConnectionResult::Cooldown: return "cooldown";
    case ConnectionResult::Exported: return "exported";
    case ConnectionResult::ExportFailed: return "export_failed";
    case ConnectionResult::Exhausted: return "exhausted";
    case ConnectionResult::NeedWiimote: return "need_wiimote";
    case ConnectionResult::Cancel: return "cancel";
    }
    return "";
}

const char* stopReasonName(StopReason reason) {
    switch(reason) {
    case StopReason::None: return "none";
    case StopReason::User: return "user";
    case StopReason::Exit: return "exit";
    case StopReason::Home: return "home";
    case StopReason::Suspend: return "suspend";
    case StopReason::ClearError: return "clear_error";
    case StopReason::Silence: return "silence";
    case StopReason::Absence: return "absence";
    case StopReason::Loss: return "loss";
    case StopReason::OtherController: return "other_controller";
    case StopReason::ExtensionChange: return "extension_change";
    case StopReason::EffectFailure: return "effect_failure";
    case StopReason::Timeout: return "timeout";
    }
    return "none";
}

const char* probeOutcomeName(ProbeOutcome outcome) {
    switch(outcome) {
    case ProbeOutcome::Present: return "present";
    case ProbeOutcome::NoController: return "no_controller";
    case ProbeOutcome::NotReady: return "not_ready";
    case ProbeOutcome::Indeterminate: return "error";
    }
    return "error";
}

const char* effectName(EffectKind kind) {
    switch(kind) {
    case EffectKind::None: return "";
    case EffectKind::Vibration: return "vibration";
    case EffectKind::Sound: return "sound";
    }
    return "";
}

std::string connectionCsvHeader() {
    return "format,app_version,kind,time_ms,channel,event,phase,extension,"
           "battery_raw,battery_valid,last_level,level_age_ms,samples,"
           "kpad_error,wpad_error,probe_error,frame_gap_ms,read_gap_ms,"
           "duration_ms,effect,result,waits,kpad_errors,wpad_errors,gaps,"
           "disconnects,reconnects,evicted,stop_reason";
}

std::string connectionCsvEscape(const std::string& value) {
    bool quote=false;
    for(char c:value) {
        if(c==',' || c=='"' || c=='\n' || c=='\r') { quote=true; break; }
    }
    if(!quote) return value;
    std::string out="\"";
    for(char c:value) {
        if(c=='"') out+="\"\"";
        else out+=c;
    }
    out+="\"";
    return out;
}

ConnectionController::ConnectionController()=default;

void ConnectionController::clearSessionHistory() {
    // Reset indices only. Avoid a full ring temporary on the Wii U stack.
    eventHead=0;
    eventCountValue=0;
    evictedCount=0;
    totalEventCount=0;
    snapshotHead=0;
    snapshotCountValue=0;
    nextSnapshotTime=connectionSnapshotMs;
    for(auto& p:phases) p=ConnectionTotals{};
    sessionTotals=ConnectionTotals{};
    stopReason=StopReason::None;
    lastPhaseStop=StopReason::None;
    lastStoppedPhase=ConnectionPhase::Observation;
}

void ConnectionController::resetSessionState() {
    clockMs=0;
    lastNow=0;
    haveLastNow=false;
    haveLastObserve=false;
    lastObserveClock=0;
    haveLastGood=false;
    lastGoodTime=0;
    silence=false;
    silenceStart=0;
    incidentPhase=silencePhase=ConnectionPhase::Observation;
    longestGap=0;
    disconnected=false;
    firstAbsenceTime=0;
    absenceActive=false;
    absencePhase=ConnectionPhase::Observation;
    haveFirstAbsence=false;
    lastNoControllerProbeValid=false;
    lastNoControllerProbeTime=0;
    lossLogged=false;
    lastObserveGood=false;
    rearmRemoteKeys=false;
    haveProbe=false;
    lastProbeClock=0;
    probeKnown=false;
    lastProbeRaw=0;
    kpadErrorActive=wpadErrorActive=probeErrorActive=false;
    activeKpadError=activeWpadError=activeProbeError=0;
    lastExtensionKnown=false;
    lastExtension=-1;
    lastGoodExtensionKnown=false;
    lastGoodExtension=-1;
    otherPresent=false;
    haveLastLevel=false;
    lastValidLevel=0;
    lastLevelTime=0;
    stable=false;
    stableSince=0;
    frameGood=false;
    blockUntil=0;
    commandOutstanding=false;
    effectRunning=false;
    selected=ConnectionMode::Observation;
    phase=ConnectionPhase::Observation;
    phaseStart=0;
    phaseEnd=0;
    nextSlotTime=0;
    sentEffects=0;
    speakerWasActive=false;
    vibrationWasActive=false;
    speakerFailureHandled=false;
    confirmNewSession=false;
    exportedOk=false;
    lastExportPath.clear();
    lastExportError.clear();
    needWiimoteNotice=false;
    touchHeld=true;
    lastRecord=ConnectionRecord{};
    gamePadKeys=KeyState{};
    remoteKeys=KeyState{};
    remoteKeyAvailable=false;
    clearSessionHistory();
}

void ConnectionController::beginSession(int channel, uint64_t now, const ConnectionRead* read) {
    resetSessionState();
    channelValue=channel;
    stoppedChannel=channel;
    nextChannelValue=channel;
    observing=true;
    showingSummary=false;
    summaryValid=false;
    suspended=false;
    haveLastNow=true;
    lastNow=now;
    rearmKeys();
    if(read) observe(now, channel, *read, false, nullptr);
}

void ConnectionController::rearmKeys() {
    gamePadKeys=KeyState{};
    remoteKeys=KeyState{};
    touchHeld=true;
}

void ConnectionController::open(int channel, uint64_t now, const ConnectionRead* initial) {
    nextChannelValue=channel;
    suspended=false;
    confirmNewSession=false;
    if(summaryValid) {
        showingSummary=true;
        observing=false;
        if(!haveLastNow) { haveLastNow=true; lastNow=now; }
        rearmKeys();
        return;
    }
    haveLastNow=true;
    lastNow=now;
    beginSession(channel, now, initial);
}

void ConnectionController::restoreSummary(uint64_t now, int nextChannel) {
    suspended=false;
    if(!summaryValid) {
        // Should not happen on a valid HOME restore; ensure a frozen summary.
        summaryValid=true;
    }
    observing=false;
    showingSummary=true;
    nextChannelValue=nextChannel;
    haveLastNow=true;
    lastNow=now;
    rearmKeys();
}

void ConnectionController::leave(uint64_t now) {
    (void)now;
    if(observing) stopMonitoring(clockMs, StopReason::Exit);
    showingSummary=false;
    observing=false;
    suspended=false;
    rearmKeys();
}

void ConnectionController::suspend(uint64_t now, StopReason reason) {
    if(observing) {
        advanceClock(now);
        if(effectRunning) stopActivePhase(clockMs, reason, true);
        stopMonitoring(clockMs, reason);
    } else if(showingSummary) {
        // Keep the frozen summary exactly as it is.
    }
    confirmNewSession=false;
    suspended=true;
    haveLastNow=true;
    lastNow=now;
    haveLastObserve=false;
    rearmKeys();
}

void ConnectionController::resume(uint64_t now) {
    suspended=false;
    haveLastNow=true;
    lastNow=now;
    haveLastObserve=false;
    rearmKeys();
    // Stay on the frozen summary: after resume the user must request a new
    // session explicitly.
    observing=false;
}

uint64_t ConnectionController::advanceClock(uint64_t now) {
    if(!haveLastNow) {
        lastNow=now;
        haveLastNow=true;
        return 0;
    }
    if(now<=lastNow) return 0;
    const uint64_t delta=now-lastNow;
    lastNow=now;
    clockMs+=delta;
    if(observing) {
        phases[static_cast<int>(phase)].monitoredMs+=delta;
        sessionTotals.monitoredMs+=delta;
    }
    return delta;
}

bool ConnectionController::probeDue(uint64_t now) const {
    if(!observing || suspended) return false;
    uint64_t projected=clockMs;
    if(haveLastNow && now>lastNow) projected+=now-lastNow;
    if(!haveProbe) return true;
    return projected>=lastProbeClock &&
           projected-lastProbeClock>=connectionProbeMs;
}

void ConnectionController::fillCounters(ConnectionRecord& record) const {
    record.waits=sessionTotals.waits;
    record.kpadErrors=sessionTotals.kpadErrors;
    record.wpadErrors=sessionTotals.wpadErrors;
    record.gaps=sessionTotals.gaps;
    record.disconnects=sessionTotals.disconnects;
    record.reconnects=sessionTotals.reconnects;
    record.evicted=evictedCount;
}

ConnectionRecord ConnectionController::makeRecord(uint64_t, const ConnectionRead* read) const {
    ConnectionRecord record=lastRecord;
    record.timeMs=clockMs;
    record.channel=channelValue;
    record.phase=phase;
    record.effect=EffectKind::None;
    record.result=ConnectionResult::None;
    record.stopReason=StopReason::None;
    record.hasDuration=false;
    record.durationMs=0;
    if(read) {
        if(read->sampled) {
            record.hasSamples=true;
            record.samples=read->samples;
            record.hasKpadError=true;
            record.kpadError=read->kpadError;
        } else {
            record.hasSamples=false;
            record.hasKpadError=false;
            record.samples=0;
            record.kpadError=0;
        }
        if(read->hasWpadError) {
            record.hasWpadError=true;
            record.wpadError=read->wpadError;
        } else {
            record.hasWpadError=false;
            record.wpadError=0;
        }
        if(read->batteryKnown) {
            record.hasBatteryRaw=true;
            record.batteryRaw=read->batteryRaw;
            record.batteryValid=read->batteryValid && read->batteryRaw>=0 &&
                                read->batteryRaw<=4;
        } else {
            record.hasBatteryRaw=false;
            record.batteryRaw=0;
            record.batteryValid=false;
        }
    }
    if(read) {
        record.hasExtension=read->hasExtension;
        record.extension=read->extension;
    }
    if(probeKnown && lastProbeClock==clockMs) {
        record.hasProbeError=true;
        record.probeError=lastProbeRaw;
    } else {
        record.hasProbeError=false;
        record.probeError=0;
    }
    if(haveLastLevel) {
        record.hasLastLevel=true;
        record.lastLevel=lastValidLevel;
        record.hasLevelAge=true;
        record.levelAgeMs=clockMs>=lastLevelTime?clockMs-lastLevelTime:0;
    } else {
        record.hasLastLevel=false;
        record.hasLevelAge=false;
        record.lastLevel=0;
        record.levelAgeMs=0;
    }
    if(lastRecord.timeMs!=clockMs && haveLastGood) {
        record.hasReadGap=true;
        record.readGapMs=clockMs>=lastGoodTime?clockMs-lastGoodTime:0;
    } else if(!haveLastGood) {
        record.hasReadGap=false;
        record.readGapMs=0;
    }
    fillCounters(record);
    return record;
}

void ConnectionController::logEvent(ConnectionEventType type, ConnectionRecord record) {
    record.timeMs=clockMs;
    fillCounters(record);
    ConnectionEvent event;
    event.type=type;
    event.record=record;
    if(eventCountValue<connectionEventCapacity) {
        eventRing[static_cast<size_t>((eventHead+eventCountValue)%connectionEventCapacity)]=event;
        eventCountValue++;
    } else {
        eventRing[static_cast<size_t>(eventHead)]=event;
        eventHead=(eventHead+1)%connectionEventCapacity;
        evictedCount++;
    }
    totalEventCount++;
}

int ConnectionController::eventStartIndex() const { return eventHead; }

ConnectionEvent ConnectionController::eventAt(int chronologicalIndex) const {
    if(chronologicalIndex<0 || chronologicalIndex>=eventCountValue) return ConnectionEvent{};
    return eventRing[static_cast<size_t>(
        (eventHead+chronologicalIndex)%connectionEventCapacity)];
}

ConnectionRecord ConnectionController::snapshotAt(int chronologicalIndex) const {
    if(chronologicalIndex<0 || chronologicalIndex>=snapshotCountValue) return ConnectionRecord{};
    return snapshotRing[static_cast<size_t>(
        (snapshotHead+chronologicalIndex)%connectionSnapshotCapacity)];
}

void ConnectionController::captureSnapshot(uint64_t) {
    ConnectionRecord record=makeRecord(clockMs, nullptr);
    record.hasProbeError=probeKnown;
    record.probeError=lastProbeRaw;
    record.effect=sessionTotals.lastEffect;
    record.result=sessionTotals.lastEffectResult;
    if(snapshotCountValue<connectionSnapshotCapacity) {
        snapshotRing[static_cast<size_t>(
            (snapshotHead+snapshotCountValue)%connectionSnapshotCapacity)]=record;
        snapshotCountValue++;
    } else {
        snapshotRing[static_cast<size_t>(snapshotHead)]=record;
        snapshotHead=(snapshotHead+1)%connectionSnapshotCapacity;
    }
}

void ConnectionController::setLastEffect(ConnectionPhase p, uint64_t time,
                                         EffectKind kind, ConnectionResult result) {
    sessionTotals.hasLastEffect=true;
    sessionTotals.lastEffectTimeMs=time;
    if(kind!=EffectKind::None) sessionTotals.lastEffect=kind;
    sessionTotals.lastEffectResult=result;
    ConnectionTotals& pt=phases[static_cast<int>(p)];
    pt.hasLastEffect=true;
    pt.lastEffectTimeMs=time;
    if(kind!=EffectKind::None) pt.lastEffect=kind;
    pt.lastEffectResult=result;
}

void ConnectionController::handleReadErrorState(const ConnectionRead& read,
        bool kpadError, bool wpadError, int probeRaw, bool hasProbeError) {
    if(kpadError) {
        if(!kpadErrorActive) {
            kpadErrorActive=true;
            activeKpadError=read.kpadError;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Start;
            r.hasKpadError=true;
            r.kpadError=read.kpadError;
            logEvent(ConnectionEventType::Error, r);
        } else if(activeKpadError!=read.kpadError) {
            activeKpadError=read.kpadError;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Change;
            r.hasKpadError=true;
            r.kpadError=read.kpadError;
            logEvent(ConnectionEventType::Error, r);
        }
    } else if(kpadErrorActive && read.sampled && read.kpadError==0) {
        kpadErrorActive=false;
        ConnectionRecord r=makeRecord(clockMs, nullptr);
        r.result=ConnectionResult::Recover;
        r.hasKpadError=true;
        r.kpadError=read.sampled?read.kpadError:0;
        logEvent(ConnectionEventType::Error, r);
    }
    if(wpadError) {
        if(!wpadErrorActive) {
            wpadErrorActive=true;
            activeWpadError=read.wpadError;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Start;
            r.hasWpadError=true;
            r.wpadError=read.wpadError;
            logEvent(ConnectionEventType::Error, r);
        } else if(activeWpadError!=read.wpadError) {
            activeWpadError=read.wpadError;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Change;
            r.hasWpadError=true;
            r.wpadError=read.wpadError;
            logEvent(ConnectionEventType::Error, r);
        }
    } else if(wpadErrorActive && read.hasWpadError && read.wpadError==0) {
        wpadErrorActive=false;
        ConnectionRecord r=makeRecord(clockMs, nullptr);
        r.result=ConnectionResult::Recover;
        r.hasWpadError=true;
        r.wpadError=read.hasWpadError?read.wpadError:0;
        logEvent(ConnectionEventType::Error, r);
    }
    (void)probeRaw;
    (void)hasProbeError;
}

void ConnectionController::openSilence(uint64_t now) {
    silence=true;
    silenceStart=lastGoodTime;
    silencePhase=absenceActive?absencePhase:incidentPhase;
    phases[static_cast<int>(silencePhase)].gaps++;
    sessionTotals.gaps++;
    longestGap=std::max(longestGap, now>=lastGoodTime?now-lastGoodTime:0);
    stable=false;
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=silencePhase;
    r.hasReadGap=true;
    r.readGapMs=now>=lastGoodTime?now-lastGoodTime:0;
    logEvent(ConnectionEventType::SilenceStart, r);
    if(effectRunning) cutPhase(now, StopReason::Silence, true);
}

void ConnectionController::closeSilence(uint64_t now) {
    if(!silence) return;
    const uint64_t duration=now>=silenceStart?now-silenceStart:0;
    longestGap=std::max(longestGap, duration);
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=silencePhase;
    r.hasDuration=true;
    r.durationMs=duration;
    r.hasReadGap=true;
    r.readGapMs=duration;
    r.result=ConnectionResult::Silence;
    logEvent(ConnectionEventType::SilenceEnd, r);
    silence=false;
}

void ConnectionController::signalAbsence(uint64_t now, ConnectionRead record,
                                         int probeRaw, bool hasProbe) {
    stable=false;
    const ConnectionPhase attr=silence?silencePhase:incidentPhase;
    if(effectRunning) cutPhase(now, StopReason::Absence, true);
    if(!absenceActive) {
        absenceActive=true;
        haveFirstAbsence=true;
        firstAbsenceTime=now;
        absencePhase=attr;
        ConnectionRecord r=makeRecord(now, &record);
        r.phase=absencePhase;
        r.result=ConnectionResult::Absence;
        if(hasProbe) {
            r.hasProbeError=true;
            r.probeError=probeRaw;
        }
        logEvent(ConnectionEventType::Absence, r);
    }
}

void ConnectionController::confirmDisconnect(uint64_t now) {
    if(disconnected) return;
    disconnected=true;
    const ConnectionPhase attr=absenceActive?absencePhase:phase;
    phases[static_cast<int>(attr)].disconnects++;
    sessionTotals.disconnects++;
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=attr;
    r.result=ConnectionResult::Disconnect;
    r.hasDuration=true;
    r.durationMs=haveFirstAbsence && now>=firstAbsenceTime?now-firstAbsenceTime:0;
    logEvent(ConnectionEventType::Disconnect, r);
}

void ConnectionController::handleProbe(uint64_t now, const ConnectionProbe& probe,
                                       ConnectionRecord base) {
    if(haveProbe && clockMs>=lastProbeClock &&
       clockMs-lastProbeClock<connectionProbeMs) return;
    haveProbe=true;
    lastProbeClock=clockMs;
    probeKnown=true;
    lastProbeRaw=probe.raw;
    (void)base;
    if(probe.outcome==ProbeOutcome::Indeterminate) {
        lastNoControllerProbeValid=false;
        stable=false;
        if(effectRunning) cutPhase(now, StopReason::ClearError, true);
        sessionTotals.probeErrors++;
        phases[static_cast<int>(phase)].probeErrors++;
        if(!probeErrorActive) {
            probeErrorActive=true;
            activeProbeError=probe.raw;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Start;
            r.hasProbeError=true;
            r.probeError=probe.raw;
            logEvent(ConnectionEventType::Error, r);
        } else if(activeProbeError!=probe.raw) {
            activeProbeError=probe.raw;
            ConnectionRecord r=makeRecord(clockMs, nullptr);
            r.result=ConnectionResult::Change;
            r.hasProbeError=true;
            r.probeError=probe.raw;
            logEvent(ConnectionEventType::Error, r);
        }
    } else if(probeErrorActive) {
        probeErrorActive=false;
        ConnectionRecord r=makeRecord(clockMs, nullptr);
        r.result=ConnectionResult::Recover;
        r.hasProbeError=true;
        r.probeError=probe.raw;
        logEvent(ConnectionEventType::Error, r);
    }
    if(probe.outcome==ProbeOutcome::NoController) {
        otherPresent=false;
        if(!absenceActive) {
            absenceActive=true;
            haveFirstAbsence=true;
            firstAbsenceTime=now;
            absencePhase=silence?silencePhase:incidentPhase;
            stable=false;
            if(effectRunning) cutPhase(now, StopReason::Absence, true);
            ConnectionRecord r=makeRecord(now, nullptr);
            r.phase=absencePhase;
            r.result=ConnectionResult::Absence;
            r.hasProbeError=true;
            r.probeError=probe.raw;
            logEvent(ConnectionEventType::Absence, r);
        } else if(effectRunning) {
            cutPhase(now, StopReason::Absence, true);
        }
        if(!disconnected) {
            if(lastNoControllerProbeValid && clockMs>=lastNoControllerProbeTime &&
               clockMs-lastNoControllerProbeTime>=connectionProbeMs) {
                confirmDisconnect(clockMs);
            }
            lastNoControllerProbeValid=true;
            lastNoControllerProbeTime=clockMs;
        }
    } else if(probe.outcome==ProbeOutcome::NotReady) {
        lastNoControllerProbeValid=false;
    } else if(probe.outcome==ProbeOutcome::Present) {
        lastNoControllerProbeValid=false;
    }
}

void ConnectionController::handleGoodRead(uint64_t now, const ConnectionRead& read,
                                          ConnectionRecord base) {
    const uint64_t oldLastGood=haveLastGood?lastGoodTime:now;
    const bool hadSilence=silence;
    if(hadSilence) closeSilence(now);
    if(disconnected) {
        disconnected=false;
        ConnectionPhase attr=absencePhase;
        phases[static_cast<int>(attr)].reconnects++;
        sessionTotals.reconnects++;
        ConnectionRecord r=makeRecord(now, &read);
        r.phase=attr;
        r.result=ConnectionResult::Recover;
        r.hasDuration=true;
        r.durationMs=haveFirstAbsence && now>=firstAbsenceTime?now-firstAbsenceTime:0;
        logEvent(ConnectionEventType::Reconnect, r);
    }
    absenceActive=false;
    haveFirstAbsence=false;
    lastNoControllerProbeValid=false;
    // Extension change detection on a valid Wiimote reading.
    bool extensionChanged=false;
    const int ext=read.extension;
    if(lastGoodExtensionKnown && lastGoodExtension!=ext) extensionChanged=true;
    lastGoodExtensionKnown=true;
    lastGoodExtension=ext;
    if(extensionChanged) {
        ConnectionPhase attr=phase;
        ConnectionRecord r=makeRecord(now, &read);
        r.phase=attr;
        r.result=ConnectionResult::Change;
        logEvent(ConnectionEventType::ExtensionChange, r);
        if(effectRunning) cutPhase(now, StopReason::ExtensionChange, true);
        stable=false;
    }
    // Battery: only a valid 0..4 reading updates the last valid level.
    if(read.batteryKnown) {
        const bool valid=read.batteryValid && read.batteryRaw>=0 && read.batteryRaw<=4;
        if(valid) {
            const bool changed=!haveLastLevel || lastValidLevel!=read.batteryRaw;
            haveLastLevel=true;
            lastValidLevel=read.batteryRaw;
            lastLevelTime=now;
            if(changed) {
                ConnectionRecord r=makeRecord(now, &read);
                logEvent(ConnectionEventType::Battery, r);
            }
        }
    }
    if(!stable) {
        stable=true;
        stableSince=now;
    }
    haveLastGood=true;
    lastGoodTime=now;
    (void)oldLastGood;
    (void)base;
}

void ConnectionController::handleOtherController(uint64_t now, const ConnectionRead& read,
                                                  ConnectionRecord base) {
    (void)base;
    stable=false;
    const ConnectionPhase attr=phase;
    if(effectRunning) cutPhase(now, StopReason::OtherController, true);
    if(!otherPresent) {
        otherPresent=true;
        ConnectionRecord r=makeRecord(now, &read);
        r.phase=attr;
        r.result=ConnectionResult::OtherController;
        logEvent(ConnectionEventType::OtherController, r);
    }
    // A Pro on the channel is never a Wiimote reconnection.
    lastNoControllerProbeValid=false;
}

void ConnectionController::handleLoss(uint64_t now, ConnectionRecord base) {
    stable=false;
    if(effectRunning) cutPhase(now, StopReason::Loss, true);
    if(lossLogged) return;
    lossLogged=true;
    ConnectionRecord r=base;
    r.timeMs=clockMs;
    fillCounters(r);
    r.result=ConnectionResult::Loss;
    logEvent(ConnectionEventType::Loss, r);
}

void ConnectionController::cutPhase(uint64_t now, StopReason reason, bool stopHardware) {
    if(!effectRunning) return;
    const ConnectionPhase stopped=phase;
    const uint64_t duration=now>=phaseStart?now-phaseStart:0;
    phases[static_cast<int>(stopped)].stopReason=reason;
    lastPhaseStop=reason;
    lastStoppedPhase=stopped;
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=stopped;
    r.result=stopReasonResult(reason);
    r.stopReason=reason;
    r.hasDuration=true;
    r.durationMs=duration;
    r.effect=stopped==ConnectionPhase::Vibration?EffectKind::Vibration:
             stopped==ConnectionPhase::Sound?EffectKind::Sound:EffectKind::None;
    logEvent(ConnectionEventType::PhaseStop, r);
    const auto& totals=phases[static_cast<int>(stopped)];
    const bool unfinished=commandOutstanding ||
        (sentEffects>0 && totals.lastEffectResult==ConnectionResult::Accepted);
    if(stopHardware && unfinished && reason!=StopReason::EffectFailure) {
        ConnectionRecord e=makeRecord(now, nullptr);
        e=withEffect(e,r.effect,ConnectionResult::Stopped);
        e.phase=stopped;
        logEvent(ConnectionEventType::Effect, e);
        setLastEffect(stopped, totals.lastEffectTimeMs, r.effect,
                      ConnectionResult::Stopped);
    }
    effectRunning=false;
    commandOutstanding=false;
    phase=ConnectionPhase::Observation;
    selected=ConnectionMode::Observation;
    blockUntil=now+connectionRestartBlockMs;
    speakerFailureHandled=false;
}

void ConnectionController::stopActivePhase(uint64_t now, StopReason reason,
                                           bool stopHardware) {
    cutPhase(now, reason, stopHardware);
}

void ConnectionController::stopMonitoring(uint64_t now, StopReason reason) {
    if(!observing) return;
    if(effectRunning) cutPhase(now, reason, true);
    ConnectionRecord r=makeRecord(now, nullptr);
    r.result=stopReasonResult(reason);
    r.stopReason=reason;
    logEvent(ConnectionEventType::Stop, r);
    stopReason=reason;
    lastPhaseStop=reason;
    phases[static_cast<int>(ConnectionPhase::Observation)].stopReason=reason;
    observing=false;
    showingSummary=true;
    summaryValid=true;
    stoppedChannel=channelValue;
    confirmNewSession=false;
    needWiimoteNotice=false;
}

bool ConnectionController::observe(uint64_t now, int channel, const ConnectionRead& read,
                                   bool decodedLost, const ConnectionProbe* probe) {
    if(!observing) return false;
    if(channel!=channelValue) return false;
    advanceClock(now);
    const uint64_t delta=haveLastObserve && clockMs>=lastObserveClock?
                         clockMs-lastObserveClock:0;
    const bool hadObserve=haveLastObserve;
    haveLastObserve=true;
    lastObserveClock=clockMs;
    frameGood=false;
    if(read.hasExtension) {
        lastExtensionKnown=true;
        lastExtension=read.extension;
        if(family(read.extension)!=Kind::Pro) otherPresent=false;
    }
    ConnectionRecord base=makeRecord(clockMs, &read);
    base.hasFrameGap=hadObserve;
    base.frameGapMs=delta;
    base.hasReadGap=haveLastGood;
    base.readGapMs=haveLastGood && clockMs>=lastGoodTime?clockMs-lastGoodTime:0;
    lastRecord=base;
    bool needStop=false;
    const bool wasRunning=effectRunning;
    if(lastObserveGood && !absenceActive) incidentPhase=phase;
    if(base.hasReadGap) longestGap=std::max(longestGap,base.readGapMs);
    auto cutPending=[&] {
        if(wasRunning && !effectRunning) needStop=true;
    };
    if(hadObserve && delta>=connectionSilenceMs) {
        ConnectionRecord r=makeRecord(clockMs, nullptr);
        r.result=ConnectionResult::None;
        r.hasDuration=true;
        r.durationMs=delta;
        r.hasFrameGap=true;
        r.frameGapMs=delta;
        logEvent(ConnectionEventType::LoopGap, r);
    }

    const bool kpadErr=read.sampled && read.kpadError!=0 && !kpadWaitCode(read.kpadError);
    const bool zeroSampleWait=read.sampled && read.kpadError==0 && read.samples==0 &&
                              (!read.hasWpadError || read.wpadError==0);
    const bool kpadWait=read.sampled &&
        (kpadWaitCode(read.kpadError) ||
         (read.kpadError==0 && read.samples==0 &&
          (!read.hasWpadError || read.wpadError==0)));
    const bool wpadErr=read.hasWpadError && read.wpadError!=0 &&
                       !wpadWaitCode(read.wpadError);
    const bool wpadWait=read.hasWpadError && wpadWaitCode(read.wpadError);
    const bool frameWait=!kpadErr && !wpadErr &&
        (kpadWait || wpadWait || zeroSampleWait);
    if(frameWait) {
        sessionTotals.waits++;
        phases[static_cast<int>(phase)].waits++;
        lastRecord=makeRecord(clockMs, nullptr);
    }
    if(kpadErr) {
        sessionTotals.kpadErrors++;
        phases[static_cast<int>(phase)].kpadErrors++;
    }
    if(wpadErr) {
        sessionTotals.wpadErrors++;
        phases[static_cast<int>(phase)].wpadErrors++;
    }
    handleReadErrorState(read, kpadErr, wpadErr, 0, false);

    // A silence opens as soon as 250 ms elapsed since the last good reading,
    // even when this frame carries a new good reading after a loop delay.
    if(haveLastGood && !silence && clockMs>=lastGoodTime &&
       clockMs-lastGoodTime>=connectionSilenceMs) {
        openSilence(clockMs);
        cutPending();
    }
    if(kpadErr || wpadErr) {
        stable=false;
        if(effectRunning) {
            cutPhase(clockMs, StopReason::ClearError, true);
            cutPending();
        }
    }

    const bool good=goodWiimoteRead(read);
    if(good) {
        lossLogged=false;
        if(disconnected || silence || absenceActive || otherPresent) rearmRemoteKeys=true;
        lastObserveGood=true;
        handleGoodRead(clockMs, read, base);
        cutPending();
        frameGood=true;
        otherPresent=false;
    } else {
        lastObserveGood=false;
        if(read.hasExtension && read.extension==kDeviceNotFound) {
            signalAbsence(clockMs, read, 0, false);
            cutPending();
        } else if(read.noControllerSignal) {
            signalAbsence(clockMs, read, 0, false);
            cutPending();
        } else if(read.hasExtension && family(read.extension)==Kind::Pro) {
            handleOtherController(clockMs, read, base);
            cutPending();
        } else if(decodedLost && !kpadErr && !wpadErr) {
            handleLoss(clockMs, base);
            cutPending();
        } else if(read.hasExtension && !isWiimoteFamily(read.extension)) {
            // Unknown or non-Wiimote family: never a reconnect.
            stable=false;
            if(effectRunning) {
                cutPhase(clockMs, StopReason::Loss, true);
                cutPending();
            }
        }
    }

    if(probe) {
        const bool wasRunningProbe=effectRunning;
        handleProbe(clockMs, *probe, base);
        if(wasRunningProbe && !effectRunning) needStop=true;
    }

    if(silence && haveLastGood && clockMs>=lastGoodTime) {
        longestGap=std::max(longestGap, clockMs-lastGoodTime);
    }
    lastRecord=makeRecord(clockMs, &read);
    lastRecord.hasReadGap=base.hasReadGap;
    lastRecord.readGapMs=base.readGapMs;
    lastRecord.hasFrameGap=hadObserve;
    lastRecord.frameGapMs=delta;

    if(clockMs>=nextSnapshotTime) {
        captureSnapshot(clockMs);
        nextSnapshotTime=clockMs+connectionSnapshotMs;
    }
    return needStop;
}

unsigned ConnectionController::readKeys(KeyState& state, bool sampled, bool available,
                                        unsigned bits) {
    if(!available) {
        state=KeyState{};
        return 0;
    }
    if(!sampled) return 0;
    unsigned edge=0;
    if(state.connected) edge=bits & ~state.held;
    state.connected=true;
    state.held=bits;
    return edge;
}

void ConnectionController::updateSelectedMode(int delta) {
    int value=static_cast<int>(selected)+delta;
    value%=connectionModeCount;
    if(value<0) value+=connectionModeCount;
    selected=static_cast<ConnectionMode>(value);
}

bool ConnectionController::tryStartPhase(ConnectionMode mode, uint64_t now,
        const ConnectionHardware& hardware, const ConnectionRead& currentRead,
        ConnectionEffectUpdate& out) {
    const bool good=goodWiimoteRead(currentRead) && frameGood;
    const bool stableNow=stable && clockMs>=stableSince &&
                         clockMs-stableSince>=connectionStableMs;
    const bool cooldown=clockMs<blockUntil;
    const bool hardwareActive=hardware.vibrationActive || hardware.speakerActive || hardware.commandPending;
    const bool pending=commandOutstanding;
    if(!good || !stableNow || hardware.sensorTransition || pending ||
       hardwareActive || cooldown) {
        const ConnectionResult reason=refusalResult(mode,good,stableNow,
            hardware.sensorTransition,pending||commandOutstanding,cooldown,hardwareActive);
        ConnectionRecord r=makeRecord(now, nullptr);
        r.phase=mode;
        r.effect=mode==ConnectionMode::Vibration?EffectKind::Vibration:
                  mode==ConnectionMode::Sound?EffectKind::Sound:EffectKind::None;
        r.result=reason;
        logEvent(ConnectionEventType::StartRefused, r);
        return false;
    }
    phase=mode;
    effectRunning=true;
    phaseStart=clockMs;
    phaseEnd=clockMs+connectionEffectMaxMs;
    nextSlotTime=clockMs;
    sentEffects=0;
    commandOutstanding=false;
    speakerWasActive=false;
    vibrationWasActive=false;
    speakerFailureHandled=false;
    phases[static_cast<int>(phase)].stopReason=StopReason::None;
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=phase;
    r.result=ConnectionResult::Start;
    r.effect=mode==ConnectionMode::Vibration?EffectKind::Vibration:
              mode==ConnectionMode::Sound?EffectKind::Sound:EffectKind::None;
    logEvent(ConnectionEventType::PhaseStart, r);
    (void)out;
    return true;
}

void ConnectionController::updateObservableEffects(uint64_t now,
        const ConnectionHardware& hardware, ConnectionEffectUpdate& out) {
    if(!effectRunning) {
        speakerWasActive=hardware.speakerActive;
        vibrationWasActive=hardware.vibrationActive;
        return;
    }
    if(phase==ConnectionPhase::Sound) {
        if(sentEffects>0 && hardware.speakerFailed && !speakerFailureHandled) {
            speakerFailureHandled=true;
            ConnectionRecord r=makeRecord(now, nullptr);
            r.phase=phase;
            r=withEffect(r,EffectKind::Sound,ConnectionResult::Failed);
            logEvent(ConnectionEventType::Effect, r);
            cutPhase(now, StopReason::EffectFailure, true);
            setLastEffect(ConnectionPhase::Sound, sessionTotals.lastEffectTimeMs,
                          EffectKind::Sound, ConnectionResult::Failed);
            out.action=ConnectionEffectAction::StopEffect;
            speakerWasActive=hardware.speakerActive;
            return;
        }
        if(speakerWasActive && !hardware.speakerActive && !hardware.speakerFailed) {
            ConnectionRecord r=makeRecord(now, nullptr);
            r.phase=phase;
            r=withEffect(r,EffectKind::Sound,ConnectionResult::Done);
            logEvent(ConnectionEventType::Effect, r);
            setLastEffect(ConnectionPhase::Sound, sessionTotals.lastEffectTimeMs,
                          EffectKind::Sound, ConnectionResult::Done);
        }
    } else if(phase==ConnectionPhase::Vibration) {
        if(vibrationWasActive && !hardware.vibrationActive) {
            ConnectionRecord r=makeRecord(now, nullptr);
            r.phase=phase;
            r=withEffect(r,EffectKind::Vibration,ConnectionResult::Done);
            logEvent(ConnectionEventType::Effect, r);
            setLastEffect(ConnectionPhase::Vibration, sessionTotals.lastEffectTimeMs,
                          EffectKind::Vibration, ConnectionResult::Done);
        }
    }
    speakerWasActive=hardware.speakerActive;
    vibrationWasActive=hardware.vibrationActive;
}

void ConnectionController::scheduleEffects(uint64_t now,
        const ConnectionHardware& hardware, const ConnectionRead& currentRead,
        ConnectionEffectUpdate& out) {
    if(!effectRunning || out.action==ConnectionEffectAction::StopEffect) return;
    if(clockMs>=phaseEnd) {
        cutPhase(now, StopReason::Timeout, true);
        out.action=ConnectionEffectAction::StopEffect;
        return;
    }
    const bool vibration=phase==ConnectionPhase::Vibration;
    const uint64_t spacing=vibration?connectionPulseSpacingMs:connectionSoundSpacingMs;
    const int maxCount=vibration?connectionMaxPulses:connectionMaxSounds;
    if(sentEffects>=maxCount) return;
    if(clockMs<nextSlotTime) return;
    const uint64_t late=clockMs-nextSlotTime;
    if(late>=spacing || late>100) {
        // Missed slots are skipped, never caught up.
        const uint64_t fromPhase=clockMs-phaseStart;
        nextSlotTime=phaseStart+(fromPhase/spacing+1)*spacing;
        return;
    }
    const bool good=goodWiimoteRead(currentRead) && frameGood;
    const bool stableNow=stable && clockMs>=stableSince &&
                         clockMs-stableSince>=connectionStableMs;
    const bool pending=commandOutstanding || hardware.commandPending;
    const bool hardwareActive=hardware.vibrationActive || hardware.speakerActive;
    const bool eligible=good && stableNow && !hardware.sensorTransition &&
                        !pending && !hardwareActive &&
                        !(vibration?hardware.vibrationActive:(sentEffects>0 && hardware.speakerFailed));
    const EffectKind kind=vibration?EffectKind::Vibration:EffectKind::Sound;
    ConnectionRecord r=makeRecord(now, nullptr);
    r.phase=phase;
    if(!eligible) {
        r=withEffect(r,kind,ConnectionResult::Skipped);
        logEvent(ConnectionEventType::Effect, r);
        const uint64_t fromPhase=clockMs-phaseStart;
        nextSlotTime=phaseStart+(fromPhase/spacing+1)*spacing;
        return;
    }
    r=withEffect(r,kind,ConnectionResult::Requested);
    logEvent(ConnectionEventType::Effect, r);
    setLastEffect(phase, clockMs, kind, ConnectionResult::Requested);
    sentEffects++;
    nextSlotTime=clockMs+spacing;
    commandOutstanding=true;
    out.action=vibration?ConnectionEffectAction::StartVibration:
                         ConnectionEffectAction::StartSound;
}

void ConnectionController::buttonCommand(uint64_t clock, uint64_t rawNow,
        const Frame& frame, const ConnectionHardware& hardware,
        const ConnectionRead& currentRead, bool decodedLost,
        unsigned gameEdge, unsigned remoteEdge, ConnectionEffectUpdate& out) {
    (void)frame; (void)decodedLost;
    const bool left=(gameEdge&Left)||(remoteEdge&Left);
    const bool right=(gameEdge&Right)||(remoteEdge&Right);
    if(monitoring() && !showingSummary && !effectRunning) {
        if(left && !right) updateSelectedMode(-1);
        else if(right && !left) updateSelectedMode(1);
    }
    const bool primary=(gameEdge&A)||(remoteEdge&A);
    const bool summary=(gameEdge&X)||(remoteEdge&One);
    const bool exportKey=(gameEdge&Y)||(remoteEdge&Two);
    const bool back=(gameEdge&B)||(remoteEdge&B);
    if(showingSummary) {
        if(back) { out.exitRequested=true; return; }
        if(confirmNewSession) {
            if(primary) {
                confirmNewSession=false;
                if(nextChannelValue>=1 && nextChannelValue<=4 &&
                   goodWiimoteRead(currentRead)) {
                    beginSession(nextChannelValue, rawNow, &currentRead);
                    out.newSessionStarted=true;
                    needWiimoteNotice=false;
                } else {
                    needWiimoteNotice=true;
                    out.noticeNeedWiimote=true;
                }
            }
            return;
        }
        if(primary) {
            confirmNewSession=true;
            needWiimoteNotice=false;
        } else if(exportKey && !exportedOk) {
            out.exportRequested=true;
        }
        return;
    }
    // Monitoring.
    if(back) {
        stopMonitoring(clock, StopReason::Exit);
        out.exitRequested=true;
        return;
    }
    if(summary) {
        const bool hadEffect=effectRunning;
        stopMonitoring(clock, StopReason::User);
        if(hadEffect) out.action=ConnectionEffectAction::StopEffect;
        return;
    }
    if(primary) {
        if(effectRunning) {
            stopActivePhase(clock, StopReason::User, true);
            out.action=ConnectionEffectAction::StopEffect;
            return;
        }
        if(selected==ConnectionMode::Observation) return;
        tryStartPhase(selected, rawNow, hardware, currentRead, out);
    }
}

void ConnectionController::touchCommand(uint64_t clock, uint64_t rawNow, int x, int y,
        const Frame& frame, const ConnectionHardware& hardware,
        const ConnectionRead& currentRead, bool decodedLost,
        ConnectionEffectUpdate& out) {
    (void)frame;
    if(inBox(x,y,connBackX0,connBackX1,connButtonY0,connButtonY1)) {
        if(showingSummary) {
            out.exitRequested=true;
            return;
        }
        stopMonitoring(clock, StopReason::Exit);
        out.exitRequested=true;
        return;
    }
    const bool primary=inBox(x,y,connPrimaryX0,connPrimaryX1,connButtonY0,connButtonY1);
    const bool secondary=inBox(x,y,connSecondaryX0,connSecondaryX1,
                               connButtonY0,connButtonY1);
    if(showingSummary) {
        if(confirmNewSession) {
            if(primary) {
                confirmNewSession=false;
                if(nextChannelValue>=1 && nextChannelValue<=4 &&
                   goodWiimoteRead(currentRead)) {
                    beginSession(nextChannelValue, rawNow, &currentRead);
                    out.newSessionStarted=true;
                    needWiimoteNotice=false;
                } else {
                    needWiimoteNotice=true;
                    out.noticeNeedWiimote=true;
                }
            } else if(secondary) {
                confirmNewSession=false;
                needWiimoteNotice=false;
            }
            return;
        }
        if(primary) {
            confirmNewSession=true;
            needWiimoteNotice=false;
        } else if(secondary && !exportedOk) {
            out.exportRequested=true;
        }
        return;
    }
    if(!effectRunning && y>=connModeY0 && y<=connModeY1) {
        for(int i=0;i<connectionModeCount;i++) {
            if(inBox(x,y,connModeX0[i],connModeX1[i],connModeY0,connModeY1)) {
                selected=static_cast<ConnectionMode>(i);
                return;
            }
        }
    }
    if(primary) {
        if(effectRunning) {
            stopActivePhase(clock, StopReason::User, true);
            out.action=ConnectionEffectAction::StopEffect;
        } else if(selected!=ConnectionMode::Observation) {
            tryStartPhase(selected, rawNow, hardware, currentRead, out);
        }
    } else if(secondary) {
        const bool hadEffect=effectRunning;
        stopMonitoring(clock, StopReason::User);
        if(hadEffect) out.action=ConnectionEffectAction::StopEffect;
    }
    (void)decodedLost;
}

ConnectionEffectUpdate ConnectionController::update(uint64_t now, int nextChannel,
        const Frame& frame, const ConnectionHardware& hardware,
        const ConnectionRead& currentRead, bool decodedLost) {
    ConnectionEffectUpdate out;
    nextChannelValue=nextChannel;
    if(suspended) return out;
    const int controlChannel=observing?channelValue:nextChannel;
    const uint64_t clock=clockMs;
    // Edge detection for the GamePad and the targeted Wiimote (base buttons
    // only; extension buttons are deliberately ignored).
    // The session clock is frozen in the summary, so use real elapsed time here.
    if(rearmRemoteKeys || (remoteKeyAvailable &&
        (now<lastRemoteKeyMs || now-lastRemoteKeyMs>=connectionSilenceMs))) {
        remoteKeys=KeyState{};
        remoteKeyAvailable=false;
        rearmRemoteKeys=false;
    }
    bool gameSampled=false;
    unsigned gameBits=0;
    if(frame[0].result==Read::Good) {
        gameSampled=true;
        gameBits=frame[0].sample.buttons;
    } else if(frame[0].result==Read::Lost) {
        gamePadKeys=KeyState{};
        touchHeld=true;
    }
    unsigned gameEdge=gameSampled?readKeys(gamePadKeys,true,true,gameBits):0;
    bool remoteSampled=false;
    unsigned remoteBits=0;
    if(controlChannel>=1 && controlChannel<=4) {
        const Input& input=frame[controlChannel];
        if(input.result==Read::Good) {
            const Kind kind=input.sample.kind;
            if(kind==Kind::Remote || kind==Kind::Nunchuk || kind==Kind::Classic) {
                if(!remoteKeyAvailable) remoteKeys=KeyState{};
                lastRemoteKeyMs=now;
                remoteKeyAvailable=true;
                remoteSampled=true;
                remoteBits=input.sample.buttons; // Base buttons only.
            } else if(kind==Kind::Pro || kind==Kind::Offline || kind==Kind::Unknown) {
                remoteKeys=KeyState{};
                remoteKeyAvailable=false;
            }
        } else if(input.result==Read::Lost) {
            remoteKeys=KeyState{};
            remoteKeyAvailable=false;
        }
    } else {
        remoteKeys=KeyState{};
        remoteKeyAvailable=false;
    }
    unsigned remoteEdge=readKeys(remoteKeys,remoteSampled,remoteKeyAvailable,remoteBits);

    // Touch start (a held contact never repeats).
    bool touchEdge=false;
    int tx=0,ty=0;
    if(frame[0].result==Read::Good) {
        const Touch& t=frame[0].sample.touch;
        touchEdge=t.down && !touchHeld && t.valid;
        touchHeld=t.down;
        tx=t.x; ty=t.y;
    }

    // Controls first, then effect scheduling on the same frame so the first
    // attempt is immediate when the phase starts.
    if((gameEdge|remoteEdge)&B) {
        out.exitRequested=true;
    } else if(touchEdge) {
        touchCommand(clock,now,tx,ty,frame,hardware,currentRead,decodedLost,out);
    }
    else if(!out.exitRequested && out.action==ConnectionEffectAction::None) {
        buttonCommand(clock,now,frame,hardware,currentRead,decodedLost,
                      gameEdge,remoteEdge,out);
    }
    if(!out.exitRequested && observing) {
        updateObservableEffects(clock,hardware,out);
        scheduleEffects(clock,hardware,currentRead,out);
    }
    return out;
}

ConnectionEffectAction ConnectionController::effectResult(uint64_t now, bool ok,
                                                           int32_t errorCode) {
    (void)now;
    if(!commandOutstanding) return ConnectionEffectAction::None;
    commandOutstanding=false;
    const EffectKind kind=phase==ConnectionPhase::Vibration?EffectKind::Vibration:
                          phase==ConnectionPhase::Sound?EffectKind::Sound:EffectKind::None;
    ConnectionRecord r=makeRecord(clockMs, nullptr);
    r.phase=phase;
    if(ok) {
        r=withEffect(r,kind,ConnectionResult::Accepted);
        logEvent(ConnectionEventType::Effect, r);
        setLastEffect(phase, sessionTotals.lastEffectTimeMs, kind,
                      ConnectionResult::Accepted);
        return ConnectionEffectAction::None;
    }
    r=withEffect(r,kind,ConnectionResult::Failed);
    logEvent(ConnectionEventType::Effect, r);
    const ConnectionPhase stoppedPhase=phase;
    cutPhase(clockMs, StopReason::EffectFailure, true);
    setLastEffect(stoppedPhase, sessionTotals.lastEffectTimeMs,
                  kind, ConnectionResult::Failed);
    (void)errorCode;
    return ConnectionEffectAction::StopEffect;
}

void ConnectionController::reportExport(bool ok, const std::string& path,
                                        const std::string& error) {
    if(ok) {
        exportedOk=true;
        lastExportPath=path;
        lastExportError.clear();
        noticeExportSucceeded=true;
    } else {
        lastExportError=error;
        noticeExportSucceeded=false;
    }
}

ConnectionStatus ConnectionController::status() const {
    if(showingSummary || !observing) return ConnectionStatus::Stopped;
    if(otherPresent) return ConnectionStatus::OtherController;
    if(disconnected) return ConnectionStatus::Disconnected;
    if(haveLastGood && !silence && clockMs>=lastGoodTime &&
       clockMs-lastGoodTime<connectionSilenceMs) return ConnectionStatus::Receiving;
    return ConnectionStatus::Silence;
}

uint64_t ConnectionController::timeSinceLastGoodMs() const {
    if(!haveLastGood || clockMs<lastGoodTime) return 0;
    return clockMs-lastGoodTime;
}

uint64_t ConnectionController::levelAgeMs() const {
    if(!haveLastLevel || clockMs<lastLevelTime) return 0;
    return clockMs-lastLevelTime;
}

ConnectionController::CsvExportResult ConnectionController::exportCsv(
        CsvFileSystem& fs, const std::string& csv) {
    CsvExportResult result;
    if(!fs.ensureMounted || !fs.mountPath || !fs.exists || !fs.makeDirectory ||
       !fs.writeNewFile || !fs.removeFile || !fs.unmount) {
        result.error="filesystem unavailable";
        return result;
    }
    Folder dir(fs);
    if(!dir.error.empty()) { result.error=dir.error; return result; }
    const auto& folder=dir.path;
    for(int number=1;number<=9999;number++) {
        char name[32];
        std::snprintf(name,sizeof name,"connection-%04d.csv",number);
        const std::string display=std::string("sd:/wiiu/gamepad-tester/")+name;
        const std::string actual=folder+"/"+name;
        if(fs.exists(fs.context,actual)) continue;
        bool incomplete=false;
        const auto written=fs.writeNewFile(fs.context,actual,csv,incomplete);
        if(written==CsvFileSystem::WriteResult::Exists) continue;
        if(written==CsvFileSystem::WriteResult::Error) {
            if(incomplete) fs.removeFile(fs.context,actual);
            result.error="write failed";
            return result;
        }
        if(incomplete) {
            fs.removeFile(fs.context,actual);
            result.error="write failed";
            return result;
        }
        result.ok=true;
        result.displayPath=display;
        return result;
    }
    result.exhausted=true;
    result.error="no free file name";
    return result;
}

namespace {
const char* boolField(bool known, bool value) {
    if(!known) return "";
    return value?"true":"false";
}

std::string intField(bool present, int value) {
    if(!present) return "";
    return std::to_string(value);
}

std::string uintField(bool present, uint64_t value) {
    if(!present) return "";
    return std::to_string(value);
}

std::string recordCsvRow(const std::string& version, const char* kind,
                         const ConnectionRecord& r, ConnectionEventType* type,
                         const ConnectionController* controller) {
    ConnectionRecord record=r;
    (void)controller;
    std::string row;
    auto add=[&](const std::string& field) {
        if(!row.empty()) row+=',';
        row+=connectionCsvEscape(field);
    };
    add(std::to_string(connectionCsvFormat));
    add(version);
    add(kind);
    add(uintField(true,record.timeMs));
    add(std::to_string(record.channel?record.channel:0));
    add(type?connectionEventName(*type):"");
    add(connectionModeName(record.phase));
    add(intField(record.hasExtension,record.extension));
    add(intField(record.hasBatteryRaw,record.batteryRaw));
    add(boolField(record.hasBatteryRaw,record.batteryValid));
    add(intField(record.hasLastLevel,record.lastLevel));
    add(uintField(record.hasLevelAge,record.levelAgeMs));
    add(intField(record.hasSamples,record.samples));
    add(intField(record.hasKpadError,record.kpadError));
    add(intField(record.hasWpadError,record.wpadError));
    add(intField(record.hasProbeError,record.probeError));
    add(uintField(record.hasFrameGap,record.frameGapMs));
    add(uintField(record.hasReadGap,record.readGapMs));
    add(uintField(record.hasDuration,record.durationMs));
    add(effectName(record.effect));
    add(connectionResultName(record.result));
    add(std::to_string(record.waits));
    add(std::to_string(record.kpadErrors));
    add(std::to_string(record.wpadErrors));
    add(std::to_string(record.gaps));
    add(std::to_string(record.disconnects));
    add(std::to_string(record.reconnects));
    add(std::to_string(record.evicted));
    add(record.stopReason==StopReason::None?"":stopReasonName(record.stopReason));
    return row;
}
} // namespace

std::string ConnectionController::buildCsv(const std::string& appVersion) const {
    std::string out=connectionCsvHeader();
    out+='\n';
    int eventIndex=0;
    int snapshotIndex=0;
    const int eventTotal=eventCountValue;
    const int snapshotTotal=snapshotCountValue;
    while(eventIndex<eventTotal || snapshotIndex<snapshotTotal) {
        bool takeEvent=false;
        if(eventIndex<eventTotal && snapshotIndex<snapshotTotal) {
            const uint64_t eventTime=eventAt(eventIndex).record.timeMs;
            const uint64_t snapshotTime=snapshotAt(snapshotIndex).timeMs;
            takeEvent=eventTime<=snapshotTime;
        } else {
            takeEvent=eventIndex<eventTotal;
        }
        if(takeEvent) {
            const ConnectionEvent ev=eventAt(eventIndex++);
            ConnectionRecord record=ev.record;
            record.channel=stoppedChannel;
            ConnectionEventType type=ev.type;
            out+=recordCsvRow(appVersion,"event",record,&type,this);
        } else {
            ConnectionRecord record=snapshotAt(snapshotIndex++);
            record.channel=stoppedChannel;
            out+=recordCsvRow(appVersion,"sample",record,nullptr,this);
        }
        out+='\n';
    }
    auto summaryLine=[&](const char* phaseName, const ConnectionTotals& t,
                         bool emitEffect, StopReason reason) {
        std::array<std::string,29> fields{};
        fields[0]=std::to_string(connectionCsvFormat);
        fields[1]=appVersion;
        fields[2]="summary";
        fields[3]=(emitEffect && t.hasLastEffect)?std::to_string(t.lastEffectTimeMs):"";
        fields[4]=std::to_string(stoppedChannel);
        fields[5]="";
        fields[6]=phaseName;
        fields[18]=std::to_string(t.monitoredMs);
        if(emitEffect && t.hasLastEffect) {
            fields[19]=effectName(t.lastEffect);
            fields[20]=connectionResultName(t.lastEffectResult);
        }
        fields[21]=std::to_string(t.waits);
        fields[22]=std::to_string(t.kpadErrors);
        fields[23]=std::to_string(t.wpadErrors);
        fields[24]=std::to_string(t.gaps);
        fields[25]=std::to_string(t.disconnects);
        fields[26]=std::to_string(t.reconnects);
        fields[27]=std::to_string(evictedCount);
        fields[28]=reason==StopReason::None?"":stopReasonName(reason);
        std::string line;
        for(std::size_t i=0;i<fields.size();i++) {
            if(i) line+=',';
            line+=connectionCsvEscape(fields[i]);
        }
        return line;
    };
    // Three phase lines then the entire session line.
    const ConnectionTotals& obs=phases[static_cast<int>(ConnectionPhase::Observation)];
    const ConnectionTotals& vib=phases[static_cast<int>(ConnectionPhase::Vibration)];
    const ConnectionTotals& snd=phases[static_cast<int>(ConnectionPhase::Sound)];
    out+=summaryLine("observation",obs,true,obs.stopReason);
    out+='\n';
    out+=summaryLine("vibration",vib,true,vib.stopReason);
    out+='\n';
    out+=summaryLine("sound",snd,true,snd.stopReason);
    out+='\n';
    out+=summaryLine("all",sessionTotals,true,stopReason);
    out+='\n';
    return out;
}

} // namespace testpad::diag
