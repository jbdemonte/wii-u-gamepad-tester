#pragma once
#include "layout.hpp"
// Diagnostics navigation and measurement tracking
// (Gamepad Tester for Wii U 1.0.0). Pure C++17 logic over src/model.hpp and the portable
// diagnostics of src/diagnostics: no WUT, no SDL, no rendering. The console
// main feeds one frame per tick, decodes the adapter reports elsewhere and
// executes the returned Action (motor, speaker, MotionPlus, infrared bar).
//
// Sources: 0 to 4 are the five pad slots of monitor.pads and frame
// (slot 0 is the GamePad, slots 1 to 4 are the KPAD channels); 5 to 8 are
// the GameCube adapter ports (source = 5 + port). Monitor is read only,
// never modified: the console main calls Monitor::update with the touch
// filtered while diagnostics are open.
//
// Conventions shared with model.hpp: `now` is a monotonic time in
// milliseconds and a Sample is fed only when its read is Good. Buttons held
// across a page change are ignored until they are released, and a touch
// held across it never fires on the new page, so no phantom gesture.
#include "diagnostics/diagnostics.hpp"
#include "model.hpp"
#include "pose.hpp"
#include "contact.hpp"
#include "words.hpp"
#include <array>
#include <cstdint>

namespace testpad::diag {
enum class Page : unsigned {
    Live,      // Live card, entry point.
    Menu,      // Tests menu, two columns of five cells.
    Buttons,   // Button control per model.
    Sticks,    // Sticks and triggers.
    LcdIntro,  // LCD instructions before the screens.
    Lcd,       // LCD colour screens, full screen.
    Touch,     // Touch grid test, full screen.
    Summary,   // Touch result screen.
    Motion,    // Motion sensors: GamePad gyro or Wiimote Tilt/Point/MotionPlus.
    Infrared,  // Tests menu entry redirected to the Wiimote Point tab.
    Rumble,    // Motor pulse on demand.
    Speaker,   // Wiimote tone on demand.
    Ports,     // GameCube adapter: pick a port, then Menu.
    Connection // Wiimote connection diagnostic (replaces LCD on remotes).
};
// Menu cell target (index row*2+col). Cell 4 is LCD for the GamePad and
// Connection for Remote/Nunchuk/Classic; cell 5 is Touch for other sources
// and Gyroscope (MotionPlus) for the Wiimote family. Drawing, navigation and
// availability share this resolution.
Page menuPage(int index, Kind kind);
enum class MotionTab : unsigned { Tilt=0, Point=1, MotionPlus=2 };
// Single destination table for the Wiimote family (Remote, Nunchuk, Classic):
// page, optional Motion tab and display word. Rendering and the controller
// both read this table, so labels, availability and focus stay aligned.
struct MenuDestination {
    Page page=Page::Live;
    bool hasTab=false;
    MotionTab tab=MotionTab::Tilt;
    Word word=Word::MenuButtons;
};
constexpr int wiimoteMenuCells=10;
bool wiimoteMenuFamily(Kind kind);
const MenuDestination& wiimoteMenuDestination(int index);
int motionTabMenuCell(MotionTab tab);
// Actions for the console main: sensor activation, motor pulse, tone,
// relative reference capture and explicit stop. Stop is emitted when a page
// with an effect or a sensor is left, and when the acting source disconnects
// or becomes unavailable. Nothing restarts by itself; the main stops any
// running effect when it calls reset().
enum class Action : unsigned { None, StartMotion, StartIR, Pulse, Play, Stop, Colour };

constexpr int gcSource0=5; // First GameCube source: 5 + port number.
constexpr int menuCols=2, menuRows=5; // Menu: ten cells, index row*2+col.
enum class MotionSensorPhase : uint8_t { Idle, Requested, Confirmed, Failed };
// Portable sensor snapshot fed by main for the pinned Wiimote.
struct SensorSample {
    bool directionValid=false,blocked=false,restoring=false;
    Mat3 direction{};
    Vec3 gyro{},angle{};
    bool modeTransition=false;
    bool valid=false;
    uint64_t timestamp=0;
    Vec3 acc;
    // Nunchuk acceleration from the same KPAD read, watched
    // separately (validity, freshness, duplicates).
    bool nunchukAccValid=false;
    Vec3 nunchukAcc;
    bool pointerValid=false;
    float pointerX=0, pointerY=0;
    MotionSensorPhase mplsPhase=MotionSensorPhase::Idle;
};
using SensorFrame=std::array<SensorSample,5>;

class Session {
public:
    Page page=Page::Live;
    int source=-1;   // -1: automatic (live card); 0 to 8: pinned source.
    int focus=0;     // Menu cell or GameCube port under the cursor.
    int adapterStatus=0;
    bool gcHolding=false;
    int progress=0;  // Shortcut progress in milliseconds, 0 to 1000.
    uint64_t now=0;
    std::array<GcPort,gcPorts> ports{}; // Last fresh GameCube decoding.
    ButtonTracker buttons,extra;        // Fed each tick of the acting source.
    StickStats left,right;
    TriggerStats l,r;
    Lcd lcd;
    TouchGrid grid;
    // Wiimote Motion sub-state. GamePad keeps the gyro view.
    MotionTab motionTab=MotionTab::Tilt;
    bool details=false;
    std::array<float,20> fps{};
    int viewIndex() const {
        return page!=Page::Motion?int(page):details?19:source==0?18:15+int(motionTab);
    }
    Contact contact;
    Touch rawTouch;
    GravityPose remotePose,nunPose;
    int displayed=-1;
    Kind accessory=Kind::Offline;
    void feedGravity(const Monitor&,const SensorFrame&);
    Gestures tilt;
    GyroPose gyro;
    bool center=false;
    std::array<unsigned,9> done{},generation{};
    std::array<bool,9> confirmed{};
    int buttonCount() const;
    int expectedButtons(const Monitor&) const;
    void finishEffect(Page origin,int slot,bool accepted,bool normal);
    unsigned availableMask(const Monitor&) const;
    PointerTest pointer;
    bool mplusRequested=false;
    // Feeds one tick and returns the single action for the main. monitor is
    // read only; currentPorts is the adapter decoding of this tick and
    // gcFresh tells whether it comes from a fresh 37 byte report. sensors
    // carries the pinned KPAD acceleration/pointer/status snapshot.
    Action update(const Monitor& monitor,const Frame& frame,
                  const std::array<GcPort,gcPorts>& currentPorts,bool gcFresh,uint64_t time,
                  const SensorFrame& sensors=SensorFrame{});
    // Back to the live card with everything disarmed: no effect restarts.
    void reset();
    // Exit Connection: Tests if the pinned source is still available,
    // otherwise the live card.
    Action leaveConnection(const Monitor& monitor);
    // HOME resume: restore the Connection page in summary without requiring
    // the Wiimote to be present.
    void restoreConnection(int channel);
    bool available(Page page,const Monitor& monitor) const;
    // Availability of one Tests cell, shared by drawing and navigation.
    bool menuCellAvailable(int index,const Monitor& monitor) const;
    // Sources whose motion view can be opened from the live card.
    static bool motionAvailable(Kind kind);
private:
    Action navigate(const Monitor&,const Frame&,const std::array<GcPort,gcPorts>&,bool,uint64_t,const SensorFrame&);
    struct InputState {
        unsigned held=0;
        bool connected=false, timing=false, blocked=false;
        uint64_t start=0;
    };
    std::array<InputState,14> inputs{}; // main, extension, adapter
    std::array<Kind,5> kinds{};
    std::array<int,5> extensions{};
    int menuOrigin=0;
    bool motionFromLive=false; // Motion opened from the home page: Back returns there.

    bool touchHeld=true, touchArmed=false;
    void measure(const Monitor&,int,uint64_t);
    void gcMeasure(int,uint64_t);
    void resetMotionTests();
};
}
