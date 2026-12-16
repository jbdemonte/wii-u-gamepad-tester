#pragma once
#include "layout.hpp"
// Portable Wiimote connection diagnostic. No WUT, no SDL.
//
// The tracker is owned by main outside Session and TestView. The console loop
// feeds one raw KPAD read per frame (already read once in main), the decoded
// buttons needed for its own edge detection, and query results. Everything
// here is deterministic and can be driven by host tests.
#include "diagnostics/diagnostics.hpp"
#include "model.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace testpad::diag {
constexpr int connectionEventCapacity=512;
constexpr int connectionSnapshotCapacity=60;
constexpr uint64_t connectionSilenceMs=250;
constexpr uint64_t connectionProbeMs=250;
constexpr uint64_t connectionSnapshotMs=1000;
constexpr uint64_t connectionStableMs=1000;
constexpr uint64_t connectionRestartBlockMs=500;
constexpr uint64_t connectionEffectMaxMs=30000;
constexpr uint64_t connectionPulseMs=300;
constexpr uint64_t connectionPulseSpacingMs=3000;
constexpr int connectionMaxPulses=10;
constexpr uint64_t connectionSoundSpacingMs=6000;
constexpr int connectionMaxSounds=5;
constexpr int connectionCsvFormat=1;

// Screen geometry on the 854x480 logical display. One resolution serves
// drawing, hit testing and availability.
constexpr int connHeaderY1=44;
constexpr int connStatusY0=48, connStatusY1=84;
constexpr int connContentY0=132, connContentY1=404;
constexpr int connFooterHintY=392;

enum class ConnectionMode : uint8_t { Observation=0, Vibration=1, Sound=2 };
using ConnectionPhase=ConnectionMode;
constexpr int connectionModeCount=3;

enum class ConnectionStatus : uint8_t {
    Receiving, Silence, Disconnected, Stopped, OtherController
};

enum class ProbeOutcome : uint8_t { Present, NoController, NotReady, Indeterminate };

enum class ConnectionEventType : uint8_t {
    Error, SilenceStart, SilenceEnd, Absence, Disconnect, Reconnect, OtherController,
    ExtensionChange, PhaseStart, PhaseStop, Effect, LoopGap, StartRefused, Battery,
    Suspend, Resume, Stop, Loss
};

enum class ConnectionResult : uint8_t {
    None, Start, Change, Recover, Requested, Accepted, Failed, Done, Stopped,
    Skipped, Refused, Timeout, User, Exit, Home, Suspend, ClearError, Silence,
    Absence, Disconnect, OtherController, ExtensionChange, Loss, EffectFailure,
    NotFresh, Unstable, SensorTransition, Pending, Cooldown, Exported, ExportFailed,
    Exhausted, NeedWiimote, Cancel
};

enum class StopReason : uint8_t {
    None, User, Exit, Home, Suspend, ClearError, Silence, Absence, Loss,
    OtherController, ExtensionChange, EffectFailure, Timeout
};

enum class EffectKind : uint8_t { None, Vibration, Sound };

enum class ConnectionEffectAction : uint8_t {
    None, StartVibration, StartSound, StopEffect
};

// One raw KPADReadEx result, filled by main once per channel per frame.
// Extension and battery are copied before Hardware::tick()/invalidation.
struct ConnectionRead {
    bool sampled=false;
    int samples=0;
    int kpadError=0;
    bool hasWpadError=false;
    int wpadError=0;
    bool hasExtension=false;
    int extension=-1;
    bool batteryKnown=false;
    int batteryRaw=0;
    bool batteryValid=false;
    bool noControllerSignal=false; // WPAD reported WPAD_ERROR_NO_CONTROLLER.
};

struct ConnectionProbe {
    int raw=0;
    ProbeOutcome outcome=ProbeOutcome::Indeterminate;
};

struct ConnectionHardware {
    bool sensorTransition=false;
    bool vibrationActive=false;
    bool speakerActive=false;
    bool speakerFailed=false;
    int32_t speakerError=0;
    bool commandPending=false;
};

struct ConnectionEffectUpdate {
    ConnectionEffectAction action=ConnectionEffectAction::None;
    bool exitRequested=false;
    bool exportRequested=false;
    bool newSessionStarted=false;
    bool noticeNeedWiimote=false;
    bool noticeExported=false;
};

struct ConnectionTotals {
    uint64_t monitoredMs=0;
    uint64_t waits=0;
    uint64_t kpadErrors=0;
    uint64_t wpadErrors=0;
    uint64_t probeErrors=0;
    uint64_t gaps=0;
    uint64_t disconnects=0;
    uint64_t reconnects=0;
    bool hasLastEffect=false;
    uint64_t lastEffectTimeMs=0;
    EffectKind lastEffect=EffectKind::None;
    ConnectionResult lastEffectResult=ConnectionResult::None;
    StopReason stopReason=StopReason::None;
};

struct ConnectionRecord {
    uint64_t timeMs=0;
    int channel=1;
    ConnectionPhase phase=ConnectionPhase::Observation;
    bool hasExtension=false;
    int extension=-1;
    bool hasBatteryRaw=false;
    int batteryRaw=0;
    bool batteryValid=false;
    bool hasLastLevel=false;
    int lastLevel=0;
    bool hasLevelAge=false;
    uint64_t levelAgeMs=0;
    bool hasSamples=false;
    int samples=0;
    bool hasKpadError=false;
    int kpadError=0;
    bool hasWpadError=false;
    int wpadError=0;
    bool hasProbeError=false;
    int probeError=0;
    bool hasFrameGap=false;
    uint64_t frameGapMs=0;
    bool hasReadGap=false;
    uint64_t readGapMs=0;
    bool hasDuration=false;
    uint64_t durationMs=0;
    EffectKind effect=EffectKind::None;
    ConnectionResult result=ConnectionResult::None;
    StopReason stopReason=StopReason::None;
    uint64_t waits=0;
    uint64_t kpadErrors=0;
    uint64_t wpadErrors=0;
    uint64_t gaps=0;
    uint64_t disconnects=0;
    uint64_t reconnects=0;
    uint64_t evicted=0;
};

struct ConnectionEvent {
    ConnectionEventType type=ConnectionEventType::Error;
    ConnectionRecord record;
};

const char* connectionModeName(ConnectionMode mode);
const char* connectionStatusWordId(ConnectionStatus status);
const char* connectionEventName(ConnectionEventType type);
const char* connectionResultName(ConnectionResult result);
const char* stopReasonName(StopReason reason);
const char* probeOutcomeName(ProbeOutcome outcome);
const char* effectName(EffectKind kind);

class ConnectionController {
public:
    ConnectionController();

    // Open the page from Tests for the selected Wiimote channel (1..4). If a
    // previous stopped summary is in RAM, show it instead of monitoring.
    void open(int channel, uint64_t now, const ConnectionRead* initial=nullptr);
    // Restore the page in summary after HOME without accessing an absent pad.
    void restoreSummary(uint64_t now, int nextChannel);
    // Exit the page: finalize a running observation into the stopped summary.
    void leave(uint64_t now);
    // HOME/background: stop outputs, freeze the summary, do not count the
    // suspended time as a loss. resume() re-anchors the clock and stays passive.
    void suspend(uint64_t now, StopReason reason=StopReason::Home);
    void resume(uint64_t now);

    // Whether the portable tracker is actively observing (not in summary).
    bool monitoring() const { return observing; }
    bool summaryShown() const { return showingSummary; }
    bool hasSummary() const { return summaryValid; }
    bool confirmPending() const { return confirmNewSession; }
    bool exportSucceeded() const { return exportedOk; }
    int summaryChannel() const { return stoppedChannel; }
    int nextChannel() const { return nextChannelValue; }
    const std::string& exportPath() const { return lastExportPath; }
    const std::string& exportError() const { return lastExportError; }
    bool noticeNeedWiimote() const { return needWiimoteNotice; }

    // Monitoring feed, called before Hardware invalidation/tick in main.
    // Returns true when an active phase was cut and main must stop outputs now.
    bool observe(uint64_t now, int channel, const ConnectionRead& read,
                 bool decodedLost, const ConnectionProbe* probe=nullptr);
    bool probeDue(uint64_t now) const;

    // UI controls, edge tracking and effect scheduling for the current frame.
    ConnectionEffectUpdate update(uint64_t now, int nextChannel, const Frame& frame,
                                  const ConnectionHardware& hardware,
                                  const ConnectionRead& currentRead,
                                  bool decodedLost);
    // Result of the StartVibration/StartSound command executed by main.
    ConnectionEffectAction effectResult(uint64_t now, bool ok, int32_t errorCode=0);
    void reportExport(bool ok, const std::string& path, const std::string& error);

    ConnectionStatus status() const;
    ConnectionMode selectedMode() const { return selected; }
    ConnectionPhase activePhase() const { return phase; }
    bool effectPhaseActive() const { return effectRunning; }
    bool activeStatus() const { return effectRunning; }
    uint64_t elapsedMs() const { return clockMs; }
    uint64_t timeSinceLastGoodMs() const;
    uint64_t longestGapMs() const { return longestGap; }
    bool hasLastGood() const { return haveLastGood; }
    bool hasLastLevel() const { return haveLastLevel; }
    int lastLevel() const { return lastValidLevel; }
    uint64_t levelAgeMs() const;
    bool confirmedDisconnected() const { return disconnected; }
    bool silenceOpen() const { return silence; }
    bool otherController() const { return otherPresent; }
    int currentExtension() const { return lastExtensionKnown?lastExtension:-1; }
    bool currentExtensionKnown() const { return lastExtensionKnown; }
    bool currentProbeKnown() const { return probeKnown; }
    int currentProbeRaw() const { return lastProbeRaw; }
    const ConnectionRecord& lastFrame() const { return lastRecord; }
    const ConnectionTotals& totals() const { return sessionTotals; }
    const ConnectionTotals& phaseTotals(ConnectionPhase p) const {
        return phases[static_cast<int>(p)];
    }
    const std::array<ConnectionEvent,connectionEventCapacity>& events() const {
        return eventRing;
    }
    int eventCount() const { return eventCountValue; }
    int eventStartIndex() const;
    ConnectionEvent eventAt(int chronologicalIndex) const;
    const std::array<ConnectionRecord,connectionSnapshotCapacity>& snapshots() const {
        return snapshotRing;
    }
    int snapshotCount() const { return snapshotCountValue; }
    ConnectionRecord snapshotAt(int chronologicalIndex) const;
    uint64_t evictedEvents() const { return evictedCount; }
    uint64_t totalEvents() const { return totalEventCount; }
    StopReason sessionStopReason() const { return stopReason; }

    // CSV built only from the stopped summary in RAM.
    std::string buildCsv(const std::string& appVersion) const;
    // Writes with the portable filesystem adapter; names 0001..9999 without
    // overwriting, removes only an incomplete file created by this call.
    struct CsvFileSystem {
        bool (*ensureMounted)(void* context, bool& mountedByUs)=nullptr;
        const char* (*mountPath)(void* context)=nullptr;
        bool (*exists)(void* context, const std::string& path)=nullptr;
        bool (*makeDirectory)(void* context, const std::string& path)=nullptr;
        enum class WriteResult { Created, Exists, Error };
        WriteResult (*writeNewFile)(void* context, const std::string& path,
                                    const std::string& data, bool& incomplete)=nullptr;
        bool (*removeFile)(void* context, const std::string& path)=nullptr;
        void (*unmount)(void* context)=nullptr;
        void* context=nullptr;
        bool (*read)(void*,const std::string&,std::string&)=nullptr;
    };
    struct CsvExportResult {
        bool ok=false;
        bool exhausted=false;
        std::string displayPath;
        std::string error;
    };
    static CsvExportResult exportCsv(CsvFileSystem& fs, const std::string& csv);

private:
    // Frame input state for one input device (GamePad or targeted Wiimote).
    struct KeyState {
        unsigned held=0;
        bool connected=false;
    };

    bool observing=false;
    bool showingSummary=false;
    bool summaryValid=false;
    bool suspended=false;
    int channelValue=1;
    int stoppedChannel=1;
    int nextChannelValue=1;
    uint64_t clockMs=0;
    uint64_t lastNow=0;
    bool haveLastNow=false;
    bool haveLastObserve=false;
    uint64_t lastObserveClock=0;

    // Read/connection state.
    bool haveLastGood=false;
    uint64_t lastGoodTime=0;
    bool silence=false;
    uint64_t silenceStart=0; // last good time at silence opening
    ConnectionPhase incidentPhase=ConnectionPhase::Observation;
    ConnectionPhase silencePhase=ConnectionPhase::Observation;
    uint64_t longestGap=0;
    bool disconnected=false;
    uint64_t firstAbsenceTime=0;
    bool absenceActive=false;
    ConnectionPhase absencePhase=ConnectionPhase::Observation;
    bool haveFirstAbsence=false;
    bool lastNoControllerProbeValid=false;
    uint64_t lastNoControllerProbeTime=0;
    bool lastObserveGood=false, lossLogged=false;
    bool rearmRemoteKeys=false;
    bool haveProbe=false;
    uint64_t lastProbeClock=0;
    bool probeKnown=false;
    int lastProbeRaw=0;
    // Per-layer error transition state.
    bool kpadErrorActive=false, wpadErrorActive=false, probeErrorActive=false;
    int activeKpadError=0, activeWpadError=0, activeProbeError=0;
    // Extension tracking.
    bool lastExtensionKnown=false;
    int lastExtension=-1;
    bool lastGoodExtensionKnown=false;
    int lastGoodExtension=-1;
    bool otherPresent=false;
    // Battery: last valid level only; raw readings stay in each record.
    bool haveLastLevel=false;
    int lastValidLevel=0;
    uint64_t lastLevelTime=0;
    // Stability and effect eligibility.
    bool stable=false;
    uint64_t stableSince=0;
    bool frameGood=false;
    uint64_t blockUntil=0;
    bool commandOutstanding=false;
    bool effectRunning=false;
    ConnectionMode selected=ConnectionMode::Observation;
    ConnectionPhase phase=ConnectionPhase::Observation;
    uint64_t phaseStart=0;
    uint64_t phaseEnd=0;
    uint64_t nextSlotTime=0;
    int sentEffects=0;
    bool speakerWasActive=false;
    bool vibrationWasActive=false;
    bool speakerFailureHandled=false;

    // UI/state.
    bool confirmNewSession=false;
    bool exportedOk=false;
    std::string lastExportPath;
    std::string lastExportError;
    bool needWiimoteNotice=false;
    bool touchHeld=true;

    // Record/history state.
    ConnectionRecord lastRecord;
    std::array<ConnectionEvent,connectionEventCapacity> eventRing{};
    int eventHead=0;
    int eventCountValue=0;
    uint64_t evictedCount=0;
    uint64_t totalEventCount=0;
    std::array<ConnectionRecord,connectionSnapshotCapacity> snapshotRing{};
    int snapshotHead=0;
    int snapshotCountValue=0;
    uint64_t nextSnapshotTime=connectionSnapshotMs;
    ConnectionTotals phases[connectionModeCount]{};
    ConnectionTotals sessionTotals{};
    StopReason stopReason=StopReason::None;
    StopReason lastPhaseStop=StopReason::None;
    ConnectionPhase lastStoppedPhase=ConnectionPhase::Observation;
    bool noticeExportSucceeded=false;

    KeyState gamePadKeys;
    KeyState remoteKeys;
    uint64_t lastRemoteKeyMs=0;
    bool remoteKeyAvailable=false;

    uint64_t advanceClock(uint64_t now);
    void beginSession(int channel, uint64_t now, const ConnectionRead* read);
    void resetSessionState();
    void clearSessionHistory();
    void rearmKeys();
    void handleReadErrorState(const ConnectionRead& read, bool kpadError, bool wpadError,
                              int probeRaw, bool hasProbeError);
    void openSilence(uint64_t now);
    void closeSilence(uint64_t now);
    void signalAbsence(uint64_t now, ConnectionRead record, int probeRaw, bool hasProbe);
    void confirmDisconnect(uint64_t now);
    void handleGoodRead(uint64_t now, const ConnectionRead& read, ConnectionRecord base);
    void handleOtherController(uint64_t now, const ConnectionRead& read, ConnectionRecord base);
    void handleLoss(uint64_t now, ConnectionRecord base);
    void handleProbe(uint64_t now, const ConnectionProbe& probe, ConnectionRecord base);
    void cutPhase(uint64_t now, StopReason reason, bool stopHardware);
    void stopActivePhase(uint64_t now, StopReason reason, bool stopHardware);
    void stopMonitoring(uint64_t now, StopReason reason);
    void logEvent(ConnectionEventType type, ConnectionRecord record);
    void captureSnapshot(uint64_t now);
    ConnectionRecord makeRecord(uint64_t now, const ConnectionRead* read) const;
    bool tryStartPhase(ConnectionMode mode, uint64_t now, const ConnectionHardware& hardware,
                       const ConnectionRead& currentRead, ConnectionEffectUpdate& out);
    void updateSelectedMode(int delta);
    unsigned readKeys(KeyState& state, bool sampled, bool available, unsigned bits);
    void touchCommand(uint64_t clock, uint64_t rawNow, int x, int y, const Frame& frame,
                      const ConnectionHardware& hardware, const ConnectionRead& currentRead,
                      bool decodedLost, ConnectionEffectUpdate& out);
    void buttonCommand(uint64_t clock, uint64_t rawNow, const Frame& frame,
                       const ConnectionHardware& hardware,
                       const ConnectionRead& currentRead, bool decodedLost,
                       unsigned gameEdge, unsigned remoteEdge, ConnectionEffectUpdate& out);
    void scheduleEffects(uint64_t now, const ConnectionHardware& hardware,
                         const ConnectionRead& currentRead, ConnectionEffectUpdate& out);
    void updateObservableEffects(uint64_t now, const ConnectionHardware& hardware,
                                 ConnectionEffectUpdate& out);
    void fillCounters(ConnectionRecord& record) const;
    void setLastEffect(ConnectionPhase p, uint64_t time, EffectKind kind,
                       ConnectionResult result);
};

// Portable CSV escape/format helpers exposed for tests.
std::string connectionCsvHeader();
std::string connectionCsvEscape(const std::string& value);
} // namespace testpad::diag
