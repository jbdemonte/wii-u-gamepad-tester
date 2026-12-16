#pragma once
#include "wiimote.hpp"

namespace testpad::diag {
Mat3 camera(float angle=38);
Mat3 poseFromUp(Vec3 up);
Mat3 yawWorld(float degrees);
struct GravityPose {
    enum State { Absent, Stale, Suspended, Valid };
    State state=Absent;
    Mat3 pose=wiimoteFlatRotation();
    Vec3 raw{},filtered{};
    float magnitude=0,roll=0,pitch=0;
    uint64_t stamp=0,lastValid=0;
    bool fresh=false,initialized=false,seen=false;
    void update(bool present,Vec3 frame,uint64_t sampleTime,uint64_t now);
    bool usable() const { return state==Valid && magnitude>=.9f && magnitude<=1.1f; }
    bool visible() const { return initialized && (state==Valid || state==Suspended); }
};
struct GyroPose {
    bool centered=false,pending=false,valid=false,heading=false;
    Mat3 reference{},base{},pose=wiimoteFlatRotation();
    float roll=0,pitch=0,yaw=0,distance=0;
    void update(bool confirmed,bool present,Mat3 direction,const GravityPose* remote,bool center);
};
struct Gestures {
    bool reference=false,latched=false,holdActive=false,refWindow=false;
    bool statusAccel=false,statusTilted=false;
    uint64_t refStart=0,holdStart=0,last=0;
    Vec3 start{},sum{};
    Mat3 correction{};
    float refRoll=0,refPitch=0,relativeRoll=0,relativePitch=0;
    float holdProgressValue=0,refProgressValue=0;
    std::array<bool,4> acquired{};
    TiltDirection holdDir{};
    void update(const GravityPose&,bool score=true);
    void cancelTimers();
    int doneCount() const;
    bool complete() const { return doneCount()==4; }
    TiltPrompt prompt() const;
};
}
