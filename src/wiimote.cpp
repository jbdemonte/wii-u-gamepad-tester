#include "pose.hpp"
#include "wiimote.hpp"

#include <cassert>
#include <algorithm>
#include <cmath>

namespace testpad::diag {
namespace {
constexpr float pi=3.14159265358979323846f;
constexpr float degPerRad=180.f/pi;
float radians(float deg) { return deg*pi/180.f; }
float norm(Vec3 v) { return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z); }
Vec3 scaled(Vec3 v,float s) { return {v.x*s,v.y*s,v.z*s}; }
Vec3 normalized(Vec3 v) {
    const float n=norm(v);
    return n>1e-8f?scaled(v,1.f/n):Vec3{0,0,0};
}
float dot(Vec3 a,Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec3 cross(Vec3 a,Vec3 b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
Mat3 rotationAxis(Vec3 axis,float angle) {
    const float c=std::cos(angle),s=std::sin(angle),t=1.f-c;
    const float x=axis.x,y=axis.y,z=axis.z;
    Mat3 r{};
    r.m[0][0]=c+x*x*t;   r.m[0][1]=-z*s+x*y*t; r.m[0][2]=y*s+x*z*t;
    r.m[1][0]=z*s+y*x*t; r.m[1][1]=c+y*y*t;    r.m[1][2]=-x*s+y*z*t;
    r.m[2][0]=-y*s+z*x*t;r.m[2][1]=x*s+z*y*t;  r.m[2][2]=c+z*z*t;
    return r;
}

bool finiteVec(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Parallel transport keeps the pose continuous through upside down. Gently
// remove accumulated yaw about the viewing axis when face up.
void transportPose(Mat3& poseMatrix,Vec3 gravity) {
    const Vec3 g=normalized(gravity);
    if(norm(g)<1e-6f) return;
    const Vec3 down={0,0,-1};
    const Vec3 w=normalized(poseMatrix.transform(g));
    const float c=std::clamp(dot(w,down),-1.f,1.f);
    const Vec3 axis=cross(w,down);
    const float sine=norm(axis);
    if(sine>1e-6f)
        poseMatrix=wiimoteMultiply(rotationAxis(scaled(axis,1.f/sine),std::atan2(sine,c)),poseMatrix);
    else if(c<0)
        poseMatrix=wiimoteMultiply(rotationAxis({1,0,0},pi),poseMatrix);
    if(g.y<0) {
        const Vec3 tip=poseMatrix.transform({0,0,1});
        if(std::hypot(tip.x,tip.y)<.2f) return;
        const float yaw=std::atan2(tip.x,tip.y);
        const float limit=-g.y*.07f;
        poseMatrix=wiimoteMultiply(rotationAxis({0,0,1},std::clamp(yaw,-limit,limit)),poseMatrix);
    }
}
}

Vec3 gravityToFrame(Vec3 raw) {
    // Assumed KPAD axes: x lateral left, y face normal up axis, z longitudinal
    // towards the tip. Flat buttons up measures (0, -1, 0). Console feedback
    // showed the raw X sign had to be inverted once (lowering the right edge
    // must give a positive roll and validate Droite): flip x, and flip z so
    // a raised tip gives +Z in the working frame. Raw KPAD values stay
    // untouched in Details.
    return {-raw.x,raw.y,-raw.z};
}

Vec3 nunchukToFrame(Vec3 raw) {
    // Nunchuk convention, isolated for testing: stick up gives (0, -1, 0);
    // raw X and Z are inverted like the corrected Wiimote.
    return {-raw.x,raw.y,-raw.z};
}

Mat3 minimalRotation(Vec3 a,Vec3 b) {
    // Fixed rotation taking unit direction a onto unit direction b, with the
    // smallest angle. The antiparallel case rotates 180 degrees around X
    // instead of dividing by a zero axis (no NaN).
    const Vec3 u=normalized(a), v=normalized(b);
    const Vec3 axis=cross(u,v);
    const float sine=norm(axis);
    const float c=dot(u,v);
    if(sine>1e-6f) return rotationAxis(scaled(axis,1.f/sine),std::atan2(sine,c));
    if(c<0.f) return rotationAxis({1,0,0},pi);
    return Mat3::identity();
}

Vec3 frameToBodyDown(Vec3 frameGravity) {
    // Working +Z is "tip raised"; gravity in body coordinates points to the
    // heel when the tip is raised, hence the opposite sign on Z only.
    return {frameGravity.x,frameGravity.y,-frameGravity.z};
}

Mat3 wiimoteFlatRotation() {
    // Columns are the images of body x, y, z: x -> right, y (face) ->
    // viewer, z (tip) -> screen up.
    Mat3 r{};
    r.m[0][0]=1;
    r.m[1][2]=1;
    r.m[2][1]=1;
    return r;
}

Mat3 wiimoteMultiply(const Mat3& a,const Mat3& b) {
    Mat3 out{};
    for(int i=0;i<3;i++)
        for(int j=0;j<3;j++) {
            float sum=0;
            for(int k=0;k<3;k++) sum+=a.m[i][k]*b.m[k][j];
            out.m[i][j]=sum;
        }
    return out;
}

Mat3 camera(float angle) { return rotationAxis({1,0,0},radians(angle-90)); }
Mat3 yawWorld(float deg) { return rotationAxis({0,0,1},radians(deg)); }
static Mat3 rows(Vec3 x,Vec3 y,Vec3 z) {
    return {{{x.x,x.y,x.z},{y.x,y.y,y.z},{z.x,z.y,z.z}}};
}
static Vec3 perpendicular(Vec3 v,Vec3 unit) {
    const auto p=scaled(unit,dot(v,unit));
    return {v.x-p.x,v.y-p.y,v.z-p.z};
}
Mat3 poseFromUp(Vec3 up) {
    up=normalized(up);
    Vec3 y=perpendicular({0,0,1},up);
    if(norm(y)<.2f) y=cross(perpendicular({1,0,0},up),up);
    y=normalized(y);
    return rows(cross(up,y),y,up);
}
static float inclination(float x) { return std::asin(std::clamp(x,-1.f,1.f))*degPerRad; }
void GravityPose::update(bool present,Vec3 frame,uint64_t time,uint64_t now) {
    fresh=false;
    if(!present || time>now || !finiteVec(frame) || !std::isfinite(norm(frame))) {
        state=seen && now-stamp>=250?Stale:Absent;
        return;
    }
    if(now-time>=250) { state=Stale; return; }
    if(seen && time<=stamp) return;
    seen=fresh=true;
    stamp=time;
    magnitude=norm(frame);
    raw=normalized(frame);
    if(magnitude<.8f || magnitude>1.2f) { state=Suspended; return; }
    state=Valid;
    if(!initialized || time-lastValid>=250) {
        filtered=raw;
        pose=poseFromUp(scaled(frameToBodyDown(filtered),-1));
    } else {
        float a=1-std::exp(-float(time-lastValid)/tiltFilterTauMs);
        Vec3 v=scaled(filtered,1-a),w=scaled(raw,a);
        filtered=normalized({v.x+w.x,v.y+w.y,v.z+w.z});
        if(norm(filtered)<.5f) filtered=raw;
        transportPose(pose,frameToBodyDown(filtered));
    }
    initialized=true;
    lastValid=time;
    roll=inclination(filtered.x);
    pitch=inclination(filtered.z);
}
static bool orthonormalize(Mat3& m) {
    Vec3 v[3];
    for(int i=0;i<3;i++) {
        v[i]={m.m[i][0],m.m[i][1],m.m[i][2]};
        if(!finiteVec(v[i]) || std::abs(norm(v[i])-1)>.05f) return false;
        for(int j=0;j<i;j++) if(std::abs(dot(v[i],v[j]))>=.05f) return false;
    }
    if(dot(cross(v[0],v[1]),v[2])<=0) return false;
    auto x=normalized(v[0]),y=normalized(perpendicular(v[1],x));
    m=rows(x,y,cross(x,y));
    return true;
}
// VPAD and (pending console verification) MotionPlus store left, face,
// forward as rows. Reflect X on both sides of the transposed delta.
static Mat3 sdkRotation(Mat3 d,Mat3 origin) {
    Mat3 r{};
    for(int i=0;i<3;i++) for(int j=0;j<3;j++)
        for(int k=0;k<3;k++)
            r.m[i][j]+=origin.m[i][k]*d.m[j][k]*((i==0)!=(j==0)?-1:1);
    return r;
}
void GyroPose::update(bool confirmed,bool present,Mat3 d,const GravityPose* remote,bool center) {
    valid=false;
    if(!confirmed) { *this={}; return; }
    if(!present || !orthonormalize(d)) { pending=false; return; }
    if(center) pending=true;
    if(!centered || pending) {
        if(remote && !remote->usable()) { pending=true; return; }
        reference=d;
        base=remote?poseFromUp(scaled(frameToBodyDown(remote->filtered),-1)):wiimoteFlatRotation();
        centered=true;
        pending=false;
    }
    valid=true;
    auto r=sdkRotation(d,reference);
    pose=wiimoteMultiply(base,r);
    auto tip=pose.transform({0,0,1});
    roll=inclination(-pose.m[2][0]);
    pitch=inclination(tip.z);
    heading=std::hypot(tip.x,tip.y)>=.2f;
    yaw=std::atan2(tip.x,tip.y)*degPerRad;
    distance=std::acos(std::clamp((r.m[0][0]+r.m[1][1]+r.m[2][2]-1)*.5f,-1.f,1.f))*degPerRad;
}

void Gestures::cancelTimers() {
    refWindow=holdActive=false;
    refProgressValue=holdProgressValue=0;
}
void Gestures::update(const GravityPose& p,bool score) {
    if(!score) {
        cancelTimers();
        if(!reference) return;
    }
    statusAccel=p.state==GravityPose::Suspended || (!reference && p.state==GravityPose::Valid && !p.usable());
    statusTilted=!reference && p.raw.y>=-std::cos(radians(45));
    if(p.state!=GravityPose::Valid || statusAccel || statusTilted) { cancelTimers(); return; }
    if(!p.fresh) return;
    auto sampleTime=p.stamp;
    if(sampleTime-last>=250) cancelTimers();
    last=sampleTime;
    if(!reference) {
        if(!refWindow || dot(start,p.filtered)<std::cos(radians(4))) {
            refWindow=true;
            refStart=sampleTime;
            start=p.filtered;
            sum={};
        }
        sum={sum.x+p.raw.x,sum.y+p.raw.y,sum.z+p.raw.z};
        refProgressValue=std::min(1.f,float(sampleTime-refStart)/500);
        if(refProgressValue<1) return;
        reference=true;
        auto initial=normalized(sum);
        correction=minimalRotation(initial,{0,-1,0});
        refRoll=inclination(initial.x);
        refPitch=inclination(initial.z);
    }
    auto corrected=correction.transform(p.filtered);
    relativeRoll=inclination(corrected.x);
    relativePitch=inclination(corrected.z);
    if(!score) return;
    // Upside-down (face away from up) never validates a gesture.
    if(corrected.y>-0.1f || p.raw.y>=0) {
        holdActive=false;
        holdProgressValue=0;
        return;
    }
    if(latched) {
        if(std::abs(relativeRoll)<=tiltNeutralDeg &&
           std::abs(relativePitch)<=tiltNeutralDeg) {
            latched=false;
        }
        holdActive=false;
        holdProgressValue=0;
        return;
    }
    const float absRoll=std::abs(relativeRoll),absPitch=std::abs(relativePitch);
    bool candidate=false;
    TiltDirection direction=TiltDirection::Left;
    if(absRoll>=tiltGestureDeg || absPitch>=tiltGestureDeg) {
        if(absRoll>=absPitch && absRoll>=tiltGestureDeg) {
            candidate=true;
            direction=relativeRoll>=0?TiltDirection::Right:TiltDirection::Left;
        } else if(absPitch>=tiltGestureDeg) {
            candidate=true;
            direction=relativePitch>=0?TiltDirection::Raise:TiltDirection::Lower;
        }
    }
    if(!candidate) {
        holdActive=false;
        holdProgressValue=0;
        return;
    }
    if(!holdActive || holdDir!=direction) {
        holdActive=true;
        holdDir=direction;
        holdStart=sampleTime;
    }
    const uint64_t elapsed=sampleTime-holdStart;
    holdProgressValue=std::min(1.f,float(elapsed)/float(tiltHoldMs));
    if(elapsed>=tiltHoldMs) {
        acquired[static_cast<int>(direction)]=true;
        latched=true;
        holdActive=false;
        holdProgressValue=0;
    }
}

int Gestures::doneCount() const {
    int count=0;
    for(bool value:acquired) if(value) count++;
    return count;
}

TiltPrompt Gestures::prompt() const {
    if(!reference) {
        if(statusAccel) return TiltPrompt::AccelRange;
        if(statusTilted) return TiltPrompt::TooTilted;
        return TiltPrompt::Hold;
    }

    if(complete()) return TiltPrompt::Done;
    if(latched) return TiltPrompt::ReturnToCentre;
    if(holdActive) {
        switch(holdDir) {
        case TiltDirection::Left: return TiltPrompt::Left;
        case TiltDirection::Right: return TiltPrompt::Right;
        case TiltDirection::Raise: return TiltPrompt::Raise;
        case TiltDirection::Lower: return TiltPrompt::Lower;
        }
    }
    const TiltDirection order[tiltDirectionCount]={
        TiltDirection::Left,TiltDirection::Right,TiltDirection::Raise,TiltDirection::Lower};
    for(TiltDirection direction:order) {
        if(acquired[static_cast<int>(direction)]) continue;
        switch(direction) {
        case TiltDirection::Left: return TiltPrompt::Left;
        case TiltDirection::Right: return TiltPrompt::Right;
        case TiltDirection::Raise: return TiltPrompt::Raise;
        case TiltDirection::Lower: return TiltPrompt::Lower;
        }
    }
    return TiltPrompt::Done;
}

void PointerTest::reset() {
    *this=PointerTest{};
}

void PointerTest::hide() {
    visible=false;
    hover=false;
    hoverIndex=-1;
    hoverStart=0;
    hoverProgressValue=0;
}

void PointerTest::mapPoint(float kx,float ky,float& x,float& y) {
    x=float(pointerAreaX0)+(kx+1.f)*0.5f*float(pointerAreaX1-pointerAreaX0);
    y=float(pointerAreaY0)+(ky+1.f)*0.5f*float(pointerAreaY1-pointerAreaY0);
}

void PointerTest::targetCentre(int index,float& x,float& y) {
    const float kx=(index&1)?pointerTargetX:-pointerTargetX;
    const float ky=(index&2)?pointerTargetY:-pointerTargetY;
    mapPoint(kx,ky,x,y);
}

void PointerTest::update(bool present,bool posValid,float kx,float ky,
                         uint64_t sampleTime,uint64_t now) {
    if(!present) { hide(); return; }
    if(now>sampleTime && now-sampleTime>=sensorSampleStaleMs) { hide(); return; }
    if(!posValid || !std::isfinite(kx) || !std::isfinite(ky) ||
       kx<-1.f || kx>1.f || ky<-1.f || ky>1.f) {
        hide();
        return;
    }
    if(haveStamp && sampleTime<=lastStamp) return; // Duplicate: no time progress.
    if(haveStamp && sampleTime>lastStamp &&
       sampleTime-lastStamp>=sensorSampleStaleMs) {
        hover=false;
        hoverIndex=-1;
        hoverStart=0;
        hoverProgressValue=0;
    }
    haveStamp=true;
    lastStamp=sampleTime;
    mapPoint(kx,ky,screenX,screenY);
    visible=true;
    int hit=-1;
    for(int i=0;i<pointerTargetCount;i++) {
        float tx=0,ty=0;
        targetCentre(i,tx,ty);
        if(std::hypot(screenX-tx,screenY-ty)<=pointerTargetRadius) { hit=i; break; }
    }
    if(hit<0) {
        hover=false;
        hoverIndex=-1;
        hoverStart=0;
        hoverProgressValue=0;
        return;
    }
    if(!hover || hoverIndex!=hit) {
        hover=true;
        hoverIndex=hit;
        hoverStart=sampleTime;
        hoverProgressValue=0;
    } else {
        const uint64_t elapsed=sampleTime-hoverStart;
        hoverProgressValue=std::min(1.f,float(elapsed)/300.f);
        if(elapsed>=300) done[hit]=true;
    }
    if(done[hit]) hoverProgressValue=1;
}

int PointerTest::doneCount() const {
    int count=0;
    for(bool value:done) if(value) count++;
    return count;
}

}
