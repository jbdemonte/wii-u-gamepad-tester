#pragma once
// Portable logic of the diagnostics.
// Testable state machines without WUT, SDL or any other dependency: button
// and stick tracking, timers and thresholds, LCD screens, touch grid, 3D
// box, GameCube adapter reports and vibration commands, effect and sensor
// states. Console integration (reads, rendering, HID client) happens in a
// separate step and feeds these types with the data of src/model.hpp.
//
// Conventions shared with model.hpp: `now` is a monotonic time in
// milliseconds (OSTicksToMilliseconds on console) and a Sample is fed only
// when its read is Good. Non-finite values are discarded, never clamped.
#include "model.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace testpad::diag {
// Durations and thresholds, in milliseconds or logical pixels.
constexpr uint64_t shortcutMs=1000;   // + and - held together: open Tests.
constexpr uint64_t gcMenuMs=1000;     // GameCube: Start held returns to menu.
constexpr uint64_t releaseMs=1000;    // Stick rest: release countdown.
constexpr uint64_t measureMs=3000;    // Stick rest: fresh measurements.
constexpr uint64_t lcdHoldMs=800;     // LCD: a touch held this long exits.
constexpr uint64_t lcdAutoMs=30000;   // LCD: auto exit after 30 s without action.
constexpr uint64_t stillMs=2000;      // Touch test: still hold exits.
constexpr uint64_t pulseMs=300;       // Vibration: pulse, at most this long.
constexpr uint64_t confirmMs=5000;    // Sensor: enable confirmation delay.
constexpr uint64_t traceMs=2000;      // Stick trace window: last two seconds.
constexpr int touchTraceMax=128;      // Bounded stick trace at 60 Hz.
constexpr int touchRestartPx=8;       // Touch: still hold reset radius.
constexpr int touchCols=16, touchRows=9;
constexpr int touchCells=touchCols*touchRows; // 144 cells, 854x480 screen.
constexpr int gcPorts=4;              // One official adapter, four ports.
constexpr int gcReportLen=37;         // Useful length of report 0x21.
constexpr int gcVibrateLen=5;         // Report 0x11: identifier + one byte per port.
constexpr uint8_t gcReportId=0x21;
constexpr uint8_t gcStatusWired=0x10;
constexpr uint8_t gcStatusWavebird=0x20;
constexpr uint8_t gcStatusMotor=0x04;
constexpr uint8_t gcInit=0x13;
constexpr uint8_t gcVibrate=0x11;

// Countdown firing once: due() is true on the first tick past the duration
// and stops. remaining() feeds the progress indicators (shortcut, still
// hold). begin() restarts, cancel() disarms without firing.
class Countdown {
    uint64_t duration, start=0;
    bool running=false;
public:
    explicit Countdown(uint64_t ms=0):duration(ms) {}
    void begin(uint64_t now) { start=now; running=true; }
    void cancel() { running=false; }
    bool active() const { return running; }
    bool due(uint64_t now);
    uint64_t remaining(uint64_t now) const;
};

// Hold detector: starts when every button of the mask is held, cancels on
// any release, fires once after ms of continuous hold. After firing it stays
// latched until the mask is released, so holding never repeats the gesture.
// Used for the + and - shortcut and for Start held on a GameCube port.
class Hold {
    unsigned want=0;
    Countdown timer;
    bool latched=false;
public:
    Hold(unsigned mask, uint64_t ms):want(mask), timer(ms) {}
    bool feed(unsigned buttons, uint64_t now);
};

// Counts press then release cycles per command of one model. A command
// counts when its cycle ends: it was pressed and then released. A command
// held at opening counts only after a release and a new full cycle. Wiimote
// and extension use separate trackers, fed respectively with Sample::buttons
// and Sample::extra; GameCube ports use one per port, fed with GcPort::
// buttons. Unknown bits are ignored.
class ButtonTracker {
    std::array<unsigned,20> count{};
    std::array<bool,20> seen{};
    std::array<bool,20> heldAtOpen{};
    bool empty=true;
public:
    void update(unsigned buttons);
    unsigned countOf(testpad::Button button) const;
    unsigned total() const;
    void reset();
};

// Phase of the stick rest measurement.
enum class RestPhase : unsigned { Idle, Release, Measuring, Done };

// One stick: position, trace of the last two seconds (bounded buffer of
// touchTraceMax samples, enough at 60 Hz), minimum and maximum per axis,
// maximum radial amplitude, and the rest measurement state machine. No dead
// zone and no correction: values are stored as provided, only the trace is
// bounded.
class StickStats {
    struct Point { float x=0, y=0; uint64_t at=0; };
    std::array<Point,touchTraceMax> trace{};
    uint8_t head=0, count=0; // head: oldest point, count: stored points.
    float minx=std::numeric_limits<float>::infinity();
    float maxx=-std::numeric_limits<float>::infinity();
    float miny=std::numeric_limits<float>::infinity();
    float maxy=-std::numeric_limits<float>::infinity();
    float radius=0, sumx=0, sumy=0, restDistance=0;
    uint32_t restSamples=0;
    bool have=false, interrupted=false;
    RestPhase state=RestPhase::Idle;
    Countdown release{releaseMs}, measure{measureMs};
public:
    Stick position; // Last valid position, as provided by the SDK.
    // Feeds one fresh sample. Non-finite values are discarded and flag the
    // measurement as interrupted. The rest sequence: startRest() arms the
    // one second release countdown, due() then moves to Measuring and
    // finally to Done; poll phase() or watch the due() transitions.
    void update(Stick stick, uint64_t now);
    void startRest(uint64_t now);
    bool due(uint64_t now);
    uint64_t remaining(uint64_t now) const {
        return state==RestPhase::Release?release.remaining(now):measure.remaining(now);
    }
    RestPhase phase() const { return state; }
    // Trace of the last two seconds, oldest first, bounded to touchTraceMax.
    void tracePoints(uint64_t now, std::vector<Stick>& out) const;
    bool extremes(float& x0, float& x1, float& y0, float& y1) const;
    float maxRadius() const { return radius; }
    // Average X/Y and maximum distance to the centre, only over valid
    // samples: false while no finite value was measured, so an interrupted
    // measurement never delivers a result.
    bool restAverage(float& x, float& y) const;
    float restRadius() const { return restDistance; }
    bool interruptedFlag() const { return interrupted; }
    void reset();
};

// Triggers L and R when transmitted: observed range of the raw levels.
// A level outside {0, 1} marks the trigger as analog.
class TriggerStats {
    float lo=std::numeric_limits<float>::infinity();
    float hi=-std::numeric_limits<float>::infinity();
    bool analog=false;
public:
    void update(float level);
    bool range(float& low, float& high) const;
    bool isAnalog() const { return analog; }
    void reset();
};

// LCD colour screens: black, white, red, green, blue, then gray. A touch
// released before 800 ms advances on release; at 800 ms it
// exits without advancing. A advances on its press edge, the last colour
// returns to the menu. B exits. The 30 s auto exit measures time without
// action: every action rearms it. Priority to the output: the timers keep
// running even while a touch is held.
enum class LcdColor : unsigned { Black, White, Red, Green, Blue, Gray, Count };
enum class LcdAction : unsigned { None, Advance, Wrap, Exit };
class Lcd {
    Countdown autoExit{lcdAutoMs};
    bool touching=false, aHeld=false, cancelled=false;
    uint64_t touchStart=0;
    // Next colour, or Count when the screen wraps back to the menu.
    LcdColor nextColour() const;
public:
    LcdColor color=LcdColor::Black;
    bool running=false;
    void begin(uint64_t now);
    // Touch state: down, valid coordinate or not, time. An invalid contact
    // is cancelled at once. A release advances when the touch was shorter
    // than 800 ms and exits otherwise; the release needs no valid flag.
    LcdAction touch(bool down, bool valid, uint64_t now);
    // A advances on its press edge (or wraps back to the menu on the last
    // colour), B exits. Holding A never repeats. A must be released before
    // a new press counts.
    LcdAction button(unsigned buttons, uint64_t now);
    // Forget a touch held across a page change; timers keep running.
    void cancelTouch();
};

// Touch grid test: 16 x 9 cells over the logical 854 x 480 screen, corners
// and edges included. Only valid observed samples check a cell, never
// interpolated ones. Checked cells are kept when the contact moves or is
// lifted; only the two second still hold countdown resets, when the contact
// becomes invalid, stops or leaves the 8 pixel radius around its start. A
// still hold of 2 s exits, with an indicator driven by remaining().
class TouchGrid {
    std::array<bool,touchCells> cells{};
    std::array<testpad::Point,touchTraceMax> trace{};
    uint8_t head=0, count=0;
    int touched=0;
    bool active=false, hasStart=false;
    int startX=0, startY=0;
    Countdown still{stillMs};
public:
    testpad::Point point;   // Last valid contact, in logical pixels.
    void begin();
    // Feeds one touch sample. Returns true once when the 2 s still hold
    // fires; the countdown stops and the grid stays for the summary.
    bool update(const testpad::Touch& touch, uint64_t now);
    bool cell(int column, int row) const;
    int total() const { return touched; }
    static int column(int x) { return x*touchCols/854; }
    static int row(int y) { return y*touchRows/480; }
    // Trace of the valid samples, oldest first, bounded to touchTraceMax.
    void tracePoints(std::vector<testpad::Point>& out) const;
    bool isActive() const { return active; }
    // True while the still hold exit countdown runs.
    bool exiting(uint64_t) const { return still.active(); }
    uint64_t remaining(uint64_t now) const { return still.remaining(now); }
};

// 3D box for the gyro test: eight vertices with colored markers, projected
// through the direction matrix. A relative reference kept in memory rotates
// the box around the orientation captured at that moment. Angles and rates
// stay in the documented units of the SDK; no absolute orientation is
// derived from a plain accelerometer.
struct Vec3 { float x=0, y=0, z=0; };
struct Mat3 {
    float m[3][3]{}; // Row-major, out = m * in, like the SDK matrix.
    static Mat3 identity();
    Vec3 transform(Vec3 v) const;
    // Extra rotation around X, then Y, then Z, in radians.
    Mat3 rotate(float rx, float ry, float rz) const;
};
struct ScreenPoint { int x=0, y=0; bool valid=false; };
// Projects one vertex: screen x to the right, y downward, z toward the
// viewer, scale in pixels per unit. A vertex at or behind the eye plane is
// invalid. The default eye distance places the unit box in front of it.
ScreenPoint project(Vec3 v, float scale, float eye=8);
// State of one GameCube port decoded from a report. Wired ports answer
// status 0x10, WaveBird ports 0x20; bit 0x04 reports motor power. Digital
// buttons map to the model.hpp flags; analog values stay raw 0 to 255
// without auto-centering, nominal mark around 128.
struct GcPort {
    bool present=false, wired=false, wavebird=false, motor=false;
    unsigned buttons=0;            // A B X Y d-pad Start Z R L (model flags).
    std::array<uint8_t,6> analog{};// X Y CX CY L R, raw 0 to 255.
    bool valid=false;              // This port answered in the last report.
};

// Decoding of the 37 byte report 0x21 of the official adapter (057e:0337),
// taking the Wii U byte order into account. Four 9 byte blocks start at
// offset 1: byte 0 status, byte 1 digital buttons, byte 2 bits 0 to 3
// Start Z R L, then analog X Y CX CY L R.
class GcReport {
public:
    // Validates the identifier and that exactly gcReportLen useful bytes were
    // received, then decodes the four blocks. data must hold at least 37
    // bytes and len the useful length received. Returns false on a bad
    // identifier or a length other than 37: the caller must not decode in
    // that case. Ports absent keep present=false and valid=false.
    static bool decode(const uint8_t* data, int len, std::array<GcPort,gcPorts>& ports);
    // Vibration command: exactly gcVibrateLen bytes, identifier 0x11 then one
    // byte per port, 1 for a motor pulse and 0 otherwise. A port is only
    // commanded when enable[i] is true and the last report shows a wired
    // controller with motor power (bit 0x04); a WaveBird port is never
    // commanded. The motor needs the USB power of the adapter.
    static std::array<uint8_t,gcVibrateLen> vibrateCommand(
        const std::array<bool,gcPorts>& enable, const std::array<GcPort,gcPorts>& ports);
    // All motors off, same layout as vibrateCommand.
    static std::array<uint8_t,gcVibrateLen> stopCommand();
};

// Vibration effect state: an explicit action starts a pulse of at most
// 300 ms on the targeted source only. Expiration, interruption or removal
// stop it without rearming; holding never repeats the pulse.
class Vibration {
    Countdown pulse{pulseMs};
    bool running=false;
public:
    void start(uint64_t now);
    void stop();
    // Feeds the effect each tick: returns true once when the pulse expires,
    // then stops. Any interruption calls stop() directly.
    bool due(uint64_t now);
    bool isRunning() const { return running; }
};

// Asynchronous sensor activation (MotionPlus, infrared): request once, wait
// for confirmation, give up after 5 s without retrying in a loop. A
// physical replacement cancels the attempt and invalidates the measurements
// of the previous connection.
enum class SensorState : unsigned { Idle, Requested, Confirmed, Failed };
class SensorGate {
    Countdown wait{confirmMs};
public:
    SensorState state=SensorState::Idle;
    bool attempted=false; // A request was already made on this connection.
    void request(uint64_t now);
    void confirm();
    void fail();
    // Replacement or departure: clears the attempt and the measurements.
    void cancel();
    // Returns true once when the confirmation delay elapsed without answer.
    bool due(uint64_t now);
    void reset();
};
}