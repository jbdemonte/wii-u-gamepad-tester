#pragma once
// Native WUT hardware layer.
//
// This file is independent of diagnostics.hpp. It only exposes simple values,
// copied measurements and the WUT calls needed by the diagnostics:
//   * call init() after KPADInit();
//   * call shutdown() before KPADShutdown(); the MotionPlus work area is kept
//     allocated after shutdown until the process ends;
//   * feed only VPADStatus / KPADStatus objects that were already read and
//     validated by the caller, via captureGamePad() and captureKPad().
//
// Source indices used by the API: 0 is the GamePad, 1..4 are the four KPAD
// channels (WPAD_CHAN_0..3). GameCube ports are indexed 0..3 separately and
// are never turned into a GamePad.
//
// All times are monotonic milliseconds. Effects are driven by tick(nowMs);
// suspend() stops every effect and cancels sensor attempts, and resume() only
// re-anchors the clock: an effect is never restarted automatically.
#include "model.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <vpad/input.h>

namespace testpad {
struct Vec2f {
    float x=0, y=0;
};
struct Vec3f {
    float x=0, y=0, z=0;
};
// Row-major 3x3 matrix: out = m * in. Matrices coming from the SDK are copied
// as rows built from its three direction vectors.
struct Mat3f {
    float m[3][3]={};
};

// Raw battery state of one source. No percentage is derived: level is the raw
// SDK value (WPADGetBatteryLevel / VPADStatus.battery), valid only when
// levelValid is true. charging/chargingKnown expose a charge or external power
// flag only when the SDK reports one (GamePad battery, Pro controller).
struct BatteryStatus {
    bool connected=false;
    bool levelValid=false;
    uint8_t level=0;
    bool wired=false;
    bool chargingKnown=false;
    bool charging=false;
};

struct GamePadMeasurements {
    bool valid=false;
    uint64_t timestampMs=0;
    Vec3f acc;
    Vec3f gyro;
    Vec3f angle;
    Mat3f direction;
};

// Measurements captured from a validated KPADStatus.
//   acc             Wiimote (or channel) acceleration, as reported.
//   nunchukAcc      Nunchuk acceleration when a Nunchuk is attached.
//   mplus*          MotionPlus velocity, angles and direction matrix kept in
//                   the SDK's documented units; valid only when MotionPlus is
//                   actually active and data came from the current connection.
//   pointer         infrared pointer, valid only when KPADStatus.posValid is
//                   true. x/y are the raw SDK coordinates, positive right and
//                   down as documented for KPAD.
//   integrated      WPADIsMplsIntegrated for a Wiimote: 1 confirmed integrated,
//                   0 not confirmed, -1 unavailable. A 0 result does not prove
//                   that no external MotionPlus is attached.
struct PadMeasurements {
    bool valid=false;
    uint64_t timestampMs=0;
    int extensionType=0;
    bool extensionKnown=false;
    int integrated=-1;
    Vec3f acc;
    bool nunchukAccValid=false;
    Vec3f nunchukAcc;
    bool mplusValid=false;
    Vec3f mplusVel;
    Vec3f mplusAngles;
    Mat3f mplusDirection;
    bool pointerValid=false;
    Vec2f pointer;
};

enum class SensorPhase : uint8_t { Idle, Requested, Confirmed, Failed };
enum class MotionPlusMode : uint8_t { None, Only, Nunchuk, Classic };
// Desired sensor of a channel, selected by the console main from Session.
enum class SensorKind : uint8_t { None, Infrared, MotionPlus };

// State of an asynchronous sensor test. supported is false when the feature
// cannot work on this source (no work area, unsupported extension, ...).
// initiallyEnabled records the state before the test; changed means this test
// changed it and must restore it on exit. deadlineMs is the 5 s confirmation
// deadline while Requested. There is no automatic retry after Failed.
struct SensorTestStatus {
    SensorPhase phase=SensorPhase::Idle;
    bool supported=false;
    bool initiallyEnabled=false;
    bool changed=false;
    MotionPlusMode previous=MotionPlusMode::None;
    MotionPlusMode mode=MotionPlusMode::None;
    int requestedMode=-1, observedMode=-1;
    uint64_t startedMs=0;
    uint64_t deadlineMs=0;
};

enum class SpeakerPhase : uint8_t {
    Idle, Starting, Playing, Stopping, Busy, Done, Failed
};

// Last reached step of the speaker protocol, kept with the counters until
// the next attempt or a connection change so the dedicated test screen can
// be photographed after playback or failure.
enum class SpeakerStep : uint8_t {
    Idle=0, OnRequested, OnConfirmed, PlayRequested, PlayConfirmed,
    Streaming, LastPacketWait, OffRequested, OffConfirmed
};

// State of the Wiimote speaker test. owned is true only when this test turned
// the speaker on and still has to turn it off on the same connection. Busy
// means the speaker was already enabled before the test and was left intact.
// step, lastCode and packetsSent describe the last attempt.
struct SpeakerStatus {
    SpeakerPhase phase=SpeakerPhase::Idle;
    SpeakerStep step=SpeakerStep::Idle;
    bool owned=false;
    uint64_t startedMs=0;
    int32_t error=0;
    int32_t lastCode=0;
    uint32_t packetsSent=0;
};

enum class GameCubeAdapterStatus : uint8_t {
    Absent, Ready, Busy, Inaccessible, Error
};

constexpr int gameCubeReportSize=37;

// Thread-safe copy of the last raw GameCube adapter report. report contains
// the 37 raw bytes including report identifier 0x21, sequence increments once
// for every accepted report, hasReport is reset when the adapter leaves or is
// invalidated, and available reports whether the official adapter interface is
// currently usable. status/error distinguish absence and access errors when
// the SDK reports one.
struct GameCubeSnapshot {
    bool available=false;
    bool hasReport=false;
    GameCubeAdapterStatus status=GameCubeAdapterStatus::Absent;
    int32_t error=0;
    uint32_t sequence=0;
    std::array<uint8_t,gameCubeReportSize> report{};
};

class Hardware {
public:
    Hardware();
    ~Hardware();
    Hardware(const Hardware&)=delete;
    Hardware& operator=(const Hardware&)=delete;

    // Call after KPADInit() and before KPADShutdown(). Reserves the
    // MotionPlus work area with KPADGetMplsWorkSize/KPADSetMplsWorkarea and
    // starts the nsyshid GameCube client. Returns true once initialized even
    // if MotionPlus is unavailable; query motionPlusWorkareaReady().
    bool init();
    // Call before KPADShutdown(). Stops all effects, restores sensor modes
    // changed by this layer, sends the GameCube motor stop before removing the
    // HID client, and tears nsyshid down. The MotionPlus work area is retained
    // allocated for the process lifetime.
    void shutdown();
    bool initialized() const;
    bool motionPlusWorkareaReady() const;

    // HOME / background / foreground handling. suspend() stops outputs,
    // cancels sensor attempts, invalidates measurements and discards the
    // GameCube snapshot; resume() only re-anchors timing without restarting
    // any effect.
    void suspend();
    void resume(uint64_t nowMs);
    // Drives timers, expiry (250 ms), sensor deadlines, speaker streaming,
    // vibration pulses and late HID operations. Never blocks.
    void tick(uint64_t nowMs);

    // Already read and validated SDK statuses. Invalid extension changes,
    // device loss and OFF are detected here. Measurements older than 250 ms
    // are invalidated by tick().
    void captureGamePad(const VPADStatus& status, uint64_t nowMs);
    void captureKPad(int source, const KPADStatus& status, uint64_t nowMs);
    // Explicit loss/disconnection of one source (0..4). Clears its
    // measurements and battery, cancels sensor attempts and stops its effects.
    void invalidateSource(int source);

    GamePadMeasurements gamePad() const;
    PadMeasurements pad(int source) const;
    BatteryStatus battery(int source) const;

    // MotionPlus test entry/exit for KPAD sources 1..4. startMotionPlus()
    // requests the mode matching the attached extension asynchronously and
    // waits for confirmation by KPADGetMplsStatus plus a valid read of the
    // same connection. Returns false only when the request could not be
    // started; progress and failure are in motionPlus(). stopMotionPlus()
    // disables MotionPlus only when this test enabled it (restores the
    // previous state) and invalidates mplus measurements.
    bool startMotionPlus(int source, uint64_t nowMs);
    void stopMotionPlus(int source);
    SensorTestStatus motionPlus(int source) const;

    // Infrared test entry/exit for Wiimote sources 1..4. Uses KPADEnableDPD
    // if needed, confirms with WPADIsDpdEnabled within 5 s, and restores the
    // initial DPD state on exit. pointerValid in PadMeasurements tells whether
    // a target is seen, independently of an activation failure.
    bool startInfrared(int source, uint64_t nowMs);
    void stopInfrared(int source);
    SensorTestStatus infrared(int source) const;
    bool dpdEnabled(int source) const;

    // Sensor arbiter per channel/connection: desired sensor (None, infrared
    // or MotionPlus). The previous sensor is stopped once, the SDK must
    // return to its initial state within 5 s, then the latest desired sensor
    // starts; a timeout marks the channel unavailable without a concurrent
    // start. Selection is non-blocking; suspend/disconnect cancels it.
    bool selectSensor(int source, SensorKind kind, uint64_t nowMs);
    SensorKind selectedSensor(int source) const;
    bool sensorRestoring(int source) const;
    bool sensorUnavailable(int source) const;
    // True while MotionPlus is being switched on or off, and shortly after. The
    // remote reconnects its accessory during that time.
    bool motionPlusSwitching(int source) const;
    // For a reading that looks like a loss or another accessory: Hold to keep
    // the last controller during a switch, Lost once that lasted three seconds
    // since the last accepted reading, Good when no switch explains it.
    Read holdReading(int source, uint64_t nowMs);

    // Vibration pulse (at most 300 ms) on exactly the targeted source 0..4.
    // Calling start while the same pulse runs does not extend it. Stops
    // automatically at expiry and on any interruption.
    bool startVibration(int source, uint64_t nowMs);
    void stopVibration(int source);
    void stopAllVibration();
    bool vibrationActive(int source) const;
    bool wpadMotorEnabled(int source) const;

    // Wiimote speaker test for sources 1..4. startSpeaker() reports Busy and
    // leaves the speaker intact when it is already enabled. The sequence is
    // ON (1), then PLAY (4) after each callback succeeds, then an original
    // low-amplitude tone encoded at 3000 Hz in packets of at most 20 bytes.
    // Playback lasts less than one second; startup commands and playback are
    // bounded by 5 s. After the last packet at least that packet's duration
    // is awaited before the normal OFF (0). Only the speaker turned on by
    // this test on the same connection is disabled. Diagnostics (step, last
    // code, packets sent) stay until the next attempt or connection change.
    bool startSpeaker(int source, uint64_t nowMs);
    void stopSpeaker(int source);
    void stopAllSpeakers();
    SpeakerStatus speaker(int source) const;

    // GameCube adapter copy and vibration. Only the official 057e:0337
    // interface is accepted; raw reports are copied without decoding.
    // Vibration is a 300 ms pulse on one port 0..3 and stops at expiry, on
    // invalidation, suspend or shutdown. Callers must not ask for vibration
    // on a WaveBird or an incompatible model.
    GameCubeSnapshot gameCube() const;
    bool startGameCubeVibration(int port, uint64_t nowMs);
    void stopGameCubeVibration(int port);
    void stopAllGameCubeVibration();
    uint8_t gameCubeVibrationMask() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    void pollRestore(int source, uint64_t nowMs);
    void stopArbiterSensor(int source, uint64_t nowMs);
    void startArbiterSensor(int source, SensorKind kind, uint64_t nowMs);
};
}
