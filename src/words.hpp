#pragma once
#include "language.hpp"
namespace testpad {
enum class Word : uint8_t {
    // Menu: the ten cells, index order of session.hpp (row*2+col).
    MenuButtons,
    MenuSticks,
    MenuMotion,
    MenuInfrared,
    MenuLcdIntro,
    MenuTouch,
    MenuRumble,
    MenuSpeaker,
    MenuPorts,
    MenuLive,     // Live view entry of the Wiimote family.
    // Source and model lines.
    Source,
    Auto,
    KindGamePad,
    KindPro,
    KindRemote,
    KindNunchuk,
    KindClassic,
    KindUnknown,
    KindNoSignal,
    // Controls: back, main action and reprise zones.
    Back,
    ActionStart,   // Begin the rest measurement on Sticks.
    ActionPulse,   // One vibration pulse on Rumble.
    ActionPlay,    // One tone on Speaker.
    ActionRestart, // Restart the grid on Summary.
    ActionLcd,     // Start the colour screens on LcdIntro.
    ActionTouch,   // Run the touch test from the menu cell.
    DpadMove,      // Cross moves the focus.
    ButtonsCycle,  // Press and release every command.
    ButtonsB,      // B never leaves the button test.
    ButtonsRestart,// The touch zone restarts the count.
    SticksRelease, // Return the sticks to rest, then wait.
    SticksHold,    // Hold still while measured.
    SticksDone,    // Rest measurement complete.
    SticksAnalog,  // Analog trigger detected.
    SticksDigital, // Digital trigger only.
    SticksRest,    // Rest result label.
    LcdIntroHelp,  // Instructions before the screens.
    LcdIntroTouch, // Tap to advance, hold to exit.
    LcdIntroA,     // A advances, B exits.
    SummaryTitle,
    SummaryCells,  // Cells checked label, value drawn dynamic.
    SummaryHold,   // Still hold exited the grid.
    SummaryResume, // Tap the centre zone to restart.
    MotionHelp,    // Rotate the controller, box follows.
    IrHelp,        // Point at the bar, dots follow.
    IrSeen,        // Target seen label.
    IrLost,        // Target lost.
    RumbleHelp,    // Pulse on demand only.
    RumbleOn,      // Motor pulsing.
    RumbleNoMotor, // No motor on this source.
    SpeakerHelp,   // Tone on demand only.
    SpeakerOn,     // Speaker playing.
    SpeakerBusy,   // Speaker already enabled, left intact.
    PortsHelp,     // Cross picks a port, A confirms, B returns.
    PortWired,
    PortWaveBird,
    PortNoMotor,
    PortEmpty,
    // Power, effects and errors.
    Battery,       // Real power level, value drawn dynamic.
    Charging,
    PowerUnknown,
    EffectOn,      // An effect runs on this source.
    ErrorSensor,   // Sensor activation failed.
    ErrorSpeaker,  // Speaker test failed.
    ErrorGc,       // Adapter error.
    ErrorSource,   // Source lost or unavailable.
    Wait,          // Waiting for a confirmation.
    Tests, Interrupted, AdapterAbsent, UsbPower, Reset, Done, GyroRequires,
    // Wiimote Tilt / Point / MotionPlus views.
    ActionStartSensor, // Start the explicit MotionPlus request.
    MotionPlusName,
    TiltPoint,     // Live card and Tests menu subtitle.
    Tilt,
    Point,
    TiltLeft,
    TiltRight,
    RaiseTip,
    LowerTip,
    ReturnCentre,
    TiltDone,
    AimSensor,
    TargetsDone,
    MotionPlusOptional,
    MotionPlusNotDetected,
    NoSensorData,
    HoldStill,
    Details,
    TabHint,
    // Wiimote connection diagnostic.
    MenuConnection,
    StatusReceiving,
    StatusSilence,
    StatusDisconnected,
    StatusStopped,
    StatusOtherController,
    ModeObservation,
    ModeVibration,
    ModeSound,
    ActionStartPhase,
    ActionStopPhase,
    ActionSummary,
    ActionNewSession,
    ActionExport,
    ActionConfirm,
    ActionCancel,
    LabelLastGood,
    LabelLongestGap,
    LabelBatteryAge,
    LabelInterruptions,
    LabelDisconnects,
    LabelReconnects,
    LabelErrors,
    LabelWaits,
    LabelRecentEvents,
    LabelRawCodes,
    LabelPhase,
    LabelLastEffect,
    LabelDuration,
    LabelExported,
    LabelExportFailed,
    LabelNeedWiimote,
    LabelElapsed,
    LabelSummaryChannel,
    LabelNextChannel,
    SleepHint,
    ConnectionHelp,
    ConnectionConfirmPrompt,
    // Direct Wiimote test menu, speaker diagnostics and retry.
    MenuTilt3D,
    MenuIrPointer,
    MenuGyroscope,
    Retry,
    SpeakerVolumeHelp,
    SpeakerPackets,
    SpeakerNoPackets,
    // Live view and gesture acquisition.
    AllTests,           // "All tests" main button on every card.
    TooTilted,          // Wiimote face not within 45 degrees of vertical.
    AccelRange,         // Acceleration norm outside 0.9..1.1 g.
    RemoteTestsHint,
    TestsDone,
    Open,
    Colour,
    Centre,
    AimTV,
    AimA,
    MovePad,
    Gestures,
    ReturnStart,
    AimEach,
    Restart,
    Close,
    Pressed,
    Tested,
    Reach,
    Trigger,
    RestAverage,
    RestOffset,
    AdapterReady,
    Readings,
    Level,
    Choose,
    Listen,
    ExitPair,
    ExitStart,
    Release,
    Busy,
    Inaccessible,
    HoldPair,
    SingleStick,
    ReleaseStick,
    Count
};
constexpr int wordCount = static_cast<int>(Word::Count);
// Translation of one diagnostics word; defined by the translation step in
// the twelve languages, never here. Never null in the rendering: fall back
// to the English table entry for an unknown id.
const char* word(Word id, Language language);
// Optional shorter localized form used before the English fallback when a
// label must fit a narrow slot (Tilt / Point on 160 logical pixels).
const char* shortWord(Word id, Language language);

}
