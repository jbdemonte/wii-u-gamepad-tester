#pragma once
#include "diagnostics/diagnostics.hpp"
#include <array>
#include <cstdint>

namespace testpad::diag {
constexpr uint64_t sensorSampleStaleMs=250;
constexpr uint64_t tiltHoldMs=200;
constexpr float tiltFilterTauMs=80.f;
constexpr float tiltGestureDeg=20.f;
constexpr float tiltNeutralDeg=10.f;

enum class TiltDirection : uint8_t { Left=0, Right=1, Raise=2, Lower=3 };
constexpr int tiltDirectionCount=4;
enum class TiltPrompt : uint8_t {
    Hold, TooTilted, AccelRange,
    Left, Right, Raise, Lower, ReturnToCentre, Done
};

// Single adapter from raw KPAD acceleration to the working gravity frame.
// Working frame: +X = right side lowered, +Y = face-up axis, +Z = tip raised.
// Gesture signs (Right, Raise, Left, Lower) and angles are defined on this
// frame and shared by prompts, angles and reference.
Vec3 gravityToFrame(Vec3 raw);
// Nunchuk axis convention, isolated for testing: stick up gives (0, -1, 0);
// raw X and Z are inverted like the corrected Wiimote.
Vec3 nunchukToFrame(Vec3 raw);
// Minimal rotation taking direction a onto direction b (unit vectors),
// handling the antiparallel case without NaN.
Mat3 minimalRotation(Vec3 a, Vec3 b);
// The pose is built from the downward gravity vector in the body frame.
// Raising the tip (+Z in the working frame) means gravity points towards the
// heel, so the body-down vector opposes Z to the positive pitch of Raise.
// This single conversion keeps the model orientation consistent with the
// prompts, roll/pitch angles and the flat reference.
Vec3 frameToBodyDown(Vec3 frameGravity);

Mat3 wiimoteFlatRotation();
Mat3 wiimoteMultiply(const Mat3&,const Mat3&);

// Linear infrared pointer test. kpad coordinates in [-1, 1] map linearly to
// the logical field [44..810] x [128..352]; positive is right and down.
// Four targets sit at KPAD centres (+-0.60, +-0.50), radius 30 logical px.
constexpr int pointerAreaX0=44, pointerAreaX1=810;
constexpr int pointerAreaY0=128, pointerAreaY1=352;
constexpr float pointerTargetX=0.60f, pointerTargetY=0.50f;
constexpr float pointerTargetRadius=30.f;
constexpr int pointerTargetCount=4;

class PointerTest {
public:
    void reset();
    void update(bool present, bool posValid, float kpadX, float kpadY,
                uint64_t sampleTime, uint64_t now);
    bool cursorVisible() const { return visible; }
    float cursorX() const { return screenX; }
    float cursorY() const { return screenY; }
    const std::array<bool,pointerTargetCount>& targets() const { return done; }
    int doneCount() const;
    bool complete() const { return doneCount()==pointerTargetCount; }
    bool hovering() const { return hover; }
    int hoverTarget() const { return hoverIndex; }
    float hoverProgress() const { return hoverProgressValue; }
    static void mapPoint(float kx,float ky,float& x,float& y);
    static void targetCentre(int index,float& x,float& y);
private:
    bool visible=false;
    float screenX=0, screenY=0;
    std::array<bool,pointerTargetCount> done{};
    bool hover=false;
    int hoverIndex=-1;
    uint64_t hoverStart=0;
    float hoverProgressValue=0;
    bool haveStamp=false;
    uint64_t lastStamp=0;
    void hide();
};

}
