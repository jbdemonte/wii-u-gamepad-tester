#include "diagnostics.hpp"
#include <cmath>

namespace testpad::diag {
bool Countdown::due(uint64_t now) {
    if(!running) return false;
    if(now-start<duration) return false;
    running=false;
    return true;
}
uint64_t Countdown::remaining(uint64_t now) const {
    if(!running) return duration;
    return now-start>=duration?0:duration-(now-start);
}
bool Hold::feed(unsigned buttons, uint64_t now) {
    if((buttons&want)!=want) { timer.cancel(); latched=false; return false; }
    if(latched) return false; // Holding never repeats the gesture.
    if(!timer.active()) timer.begin(now);
    if(timer.due(now)) { latched=true; return true; }
    return false;
}

// The Button flags of model.hpp are the consecutive powers of two 1<<0 to
// 1<<19, so a mask maps to its index directly.
static int buttonIndex(unsigned bit) {
    for(int i=0;i<20;i++) if(bit==(1u<<i)) return i;
    return -1;
}
void ButtonTracker::update(unsigned buttons) {
    if(empty) {
        for(int i=0;i<20;i++) heldAtOpen[i]=(buttons&(1u<<i))!=0;
        empty=false;
    }
    for(int i=0;i<20;i++) {
        const unsigned bit=1u<<i;
        if(heldAtOpen[i]) {
            if(!(buttons&bit)) heldAtOpen[i]=false;
            continue;
        }
        if(buttons&bit) {
            seen[i]=true;
        } else if(seen[i]) {
            seen[i]=false;
            count[i]++;                 // The press then release cycle ends: count.
        }
    }
}
unsigned ButtonTracker::countOf(testpad::Button button) const {
    const int i=buttonIndex(button);
    return i<0?0:count[i];
}
unsigned ButtonTracker::total() const {
    unsigned sum=0;
    for(unsigned c:count) sum+=c;
    return sum;
}
void ButtonTracker::reset() {
    count={};
    seen={};
    heldAtOpen={};
    empty=true;
}

void StickStats::update(Stick stick, uint64_t now) {
    if(!std::isfinite(stick.x) || !std::isfinite(stick.y)) {
        if(state==RestPhase::Release || state==RestPhase::Measuring) interrupted=true;
        return;
    }
    position=stick;
    have=true;
    minx=std::min(minx,stick.x);
    maxx=std::max(maxx,stick.x);
    miny=std::min(miny,stick.y);
    maxy=std::max(maxy,stick.y);
    radius=std::max(radius,std::hypot(stick.x,stick.y));
    trace[(head+count)%touchTraceMax]={stick.x,stick.y,now};
    if(count<touchTraceMax) count++;
    else head=(head+1)%touchTraceMax; // Full: the push overwrites the oldest point.
    while(count && now-trace[head].at>traceMs) { head=(head+1)%touchTraceMax; count--; }
    if(state==RestPhase::Measuring) {
        sumx+=stick.x;
        sumy+=stick.y;
        restSamples++;
        restDistance=std::max(restDistance,std::hypot(stick.x,stick.y));
    }
}
void StickStats::startRest(uint64_t now) {
    state=RestPhase::Release;
    interrupted=false;
    release.begin(now);
    measure.cancel();
}
bool StickStats::due(uint64_t now) {
    if(state==RestPhase::Release && release.due(now)) {
        state=RestPhase::Measuring;
        sumx=sumy=0;
        restSamples=0;
        restDistance=0;
        measure.begin(now);
        return true;
    }
    if(state==RestPhase::Measuring && measure.due(now)) {
        state=RestPhase::Done;
        return true;
    }
    return false;
}
void StickStats::tracePoints(uint64_t now, std::vector<Stick>& out) const {
    out.clear();
    for(int i=0;i<count;i++) {
        const Point& p=trace[(head+i)%touchTraceMax];
        if(now-p.at<=traceMs) out.push_back({p.x,p.y});
    }
}
bool StickStats::extremes(float& x0, float& x1, float& y0, float& y1) const {
    if(!have) return false;
    x0=minx; x1=maxx; y0=miny; y1=maxy;
    return true;
}
bool StickStats::restAverage(float& x, float& y) const {
    // Only valid results: at least one finite sample was measured.
    if(!restSamples || interrupted || state!=RestPhase::Done) return false;
    x=sumx/restSamples;
    y=sumy/restSamples;
    return true;
}
void StickStats::reset() {
    trace={};
    head=count=0;
    minx=std::numeric_limits<float>::infinity();
    maxx=-std::numeric_limits<float>::infinity();
    miny=std::numeric_limits<float>::infinity();
    maxy=-std::numeric_limits<float>::infinity();
    radius=sumx=sumy=restDistance=0;
    restSamples=0;
    have=false;
    interrupted=false;
    state=RestPhase::Idle;
    release.cancel();
    measure.cancel();
    position={};
}

void TriggerStats::update(float level) {
    if(!std::isfinite(level)) return;
    lo=std::min(lo,level);
    hi=std::max(hi,level);
    if(level!=0.f && level!=1.f) analog=true;
}
bool TriggerStats::range(float& low, float& high) const {
    if(lo>hi) return false;
    low=lo; high=hi;
    return true;
}
void TriggerStats::reset() {
    lo=std::numeric_limits<float>::infinity();
    hi=-std::numeric_limits<float>::infinity();
    analog=false;
}

LcdColor Lcd::nextColour() const {
    // No direct enum increment: one explicit step, Count closes the cycle.
    const unsigned v=static_cast<unsigned>(color)+1;
    return static_cast<LcdColor>(v>=static_cast<unsigned>(LcdColor::Count)
                                  ?static_cast<unsigned>(LcdColor::Count):v);
}
void Lcd::begin(uint64_t now) {
    color=LcdColor::Black;
    running=true;
    touching=cancelled=false;
    aHeld=false;
    touchStart=0;
    autoExit.begin(now);
}
LcdAction Lcd::touch(bool down, bool valid, uint64_t now) {
    if(!running) return LcdAction::None;
    if(autoExit.due(now)) { running=false; return LcdAction::Exit; }
    if(down && !valid) cancelled=true;
    if(cancelled) {
        touching=false;
        cancelled=down;
        return LcdAction::None;
    }
    if(down && !touching) {
        touching=true;
        touchStart=now;
    }
    if(touching && now-touchStart>=lcdHoldMs) {
        running=false;
        return LcdAction::Exit;
    }
    if(down) return LcdAction::None;
    if(!touching) return LcdAction::None;
    touching=false;
    autoExit.begin(now); // A rearms the 30 s without-action timer.
    const LcdColor next=nextColour();
    color=next;
    if(next==LcdColor::Count) { running=false; return LcdAction::Wrap; }
    return LcdAction::Advance;
}
LcdAction Lcd::button(unsigned buttons, uint64_t now) {
    if(!running) return LcdAction::None;
    if(autoExit.due(now)) { running=false; return LcdAction::Exit; }
    const bool a=(buttons&testpad::A)!=0, b=(buttons&testpad::B)!=0;
    const bool edge=a&&!aHeld; // Press edge only: holding never repeats.
    aHeld=a;
    if(b) { running=false; return LcdAction::Exit; }
    if(edge) {
        autoExit.begin(now); // A rearms the 30 s without-action timer.
        const LcdColor next=nextColour();
        color=next;
        if(next==LcdColor::Count) { running=false; return LcdAction::Wrap; }
        return LcdAction::Advance;
    }
    return LcdAction::None;
}
void Lcd::cancelTouch() {
    touching=false;
}

void TouchGrid::begin() {
    cells={};
    trace={};
    head=count=0;
    touched=0;
    active=true;
    hasStart=false;
    still.cancel();
    point={};
}
bool TouchGrid::update(const testpad::Touch& touch, uint64_t now) {
    if(!active) return false;
    if(!touch.down || !touch.valid) {
        // Contact lost or invalid: the checked cells stay, the still hold
        // countdown resets and a new contact opens a new session.
        still.cancel();
        hasStart=false;
        return false;
    }
    const int x=touch.x, y=touch.y;
    if(x<0 || x>=854 || y<0 || y>=480) { // Off screen: same reset, cells stay.
        still.cancel();
        hasStart=false;
        return false;
    }
    if(!hasStart) { // First valid sample of a new contact session.
        hasStart=true;
        startX=x;
        startY=y;
        still.begin(now);
    } else if(std::hypot(float(x-startX),float(y-startY))>touchRestartPx) {
        // Out of the 8 pixel radius: the still hold restarts here, the grid
        // keeps its cells.
        startX=x;
        startY=y;
        still.begin(now);
    }
    point={x,y};
    const int index=row(y)*touchCols+column(x);
    if(!cells[index]) { cells[index]=true; touched++; }
    trace[(head+count)%touchTraceMax]={x,y};
    if(count<touchTraceMax) count++;
    else head=(head+1)%touchTraceMax;
    return still.due(now); // True once when the 2 s still hold fires.
}
bool TouchGrid::cell(int column, int row) const {
    if(column<0 || column>=touchCols || row<0 || row>=touchRows) return false;
    return cells[row*touchCols+column];
}
void TouchGrid::tracePoints(std::vector<testpad::Point>& out) const {
    out.clear();
    for(int i=0;i<count;i++) out.push_back(trace[(head+i)%touchTraceMax]);
}

Mat3 Mat3::identity() {
    Mat3 r;
    for(int i=0;i<3;i++) r.m[i][i]=1;
    return r;
}
Vec3 Mat3::transform(Vec3 v) const {
    return {m[0][0]*v.x+m[0][1]*v.y+m[0][2]*v.z,
            m[1][0]*v.x+m[1][1]*v.y+m[1][2]*v.z,
            m[2][0]*v.x+m[2][1]*v.y+m[2][2]*v.z};
}
Mat3 Mat3::rotate(float rx, float ry, float rz) const {
    // Extra rotation applied after this matrix: R = Rx * Ry * Rz.
    const float cx=std::cos(rx), sx=std::sin(rx);
    const float cy=std::cos(ry), sy=std::sin(ry);
    const float cz=std::cos(rz), sz=std::sin(rz);
    Mat3 r{};
    r.m[0][0]=cy*cz;
    r.m[0][1]=-cy*sz;
    r.m[0][2]=sy;
    r.m[1][0]=cx*sz+sx*sy*cz;
    r.m[1][1]=cx*cz-sx*sy*sz;
    r.m[1][2]=-sx*cy;
    r.m[2][0]=sx*sz-cx*sy*cz;
    r.m[2][1]=sx*cz+cx*sy*sz;
    r.m[2][2]=cx*cy;
    Mat3 out{};
    for(int i=0;i<3;i++)
        for(int j=0;j<3;j++) {
            float sum=0;
            for(int k=0;k<3;k++) sum+=m[i][k]*r.m[k][j];
            out.m[i][j]=sum;
        }
    return out;
}
ScreenPoint project(Vec3 v, float scale, float eye) {
    const float depth=eye-v.z; // z grows toward the viewer, eye in front.
    if(depth<=0.001f) return {};
    return {int(std::lround(v.x*scale*eye/depth)),int(std::lround(-v.y*scale*eye/depth)),true};
}
static unsigned gcButtons(unsigned b1, unsigned b2) {
    unsigned out=0;
    if(b1&0x01) out|=testpad::A;
    if(b1&0x02) out|=testpad::B;
    if(b1&0x04) out|=testpad::X;
    if(b1&0x08) out|=testpad::Y;
    if(b1&0x10) out|=testpad::Left;
    if(b1&0x20) out|=testpad::Right;
    if(b1&0x40) out|=testpad::Down;
    if(b1&0x80) out|=testpad::Up;
    if(b2&0x01) out|=testpad::Plus;  // Start.
    if(b2&0x02) out|=testpad::Z;
    if(b2&0x04) out|=testpad::R;
    if(b2&0x08) out|=testpad::L;
    return out;
}
bool GcReport::decode(const uint8_t* data, int len, std::array<GcPort,gcPorts>& ports) {
    if(!data || len!=gcReportLen || data[0]!=gcReportId) return false;
    std::array<GcPort,gcPorts> next{};
    for(int p=0;p<gcPorts;p++) {
        const uint8_t* block=data+1+9*p;
        const unsigned status=block[0];
        const bool wired=status&gcStatusWired, wavebird=status&gcStatusWavebird;
        if(!wired && !wavebird) continue; // Port absent: no status bit set.
        auto& port=next[p];
        port={};
        port.present=true;
        port.wired=wired!=0;
        port.wavebird=wavebird!=0;
        port.motor=(status&gcStatusMotor)!=0;
        port.buttons=gcButtons(block[1],block[2]);
        port.analog={block[3],block[4],block[5],block[6],block[7],block[8]};
        port.valid=true;
    }
    ports=next;
    return true;
}
std::array<uint8_t,gcVibrateLen> GcReport::vibrateCommand(
    const std::array<bool,gcPorts>& enable, const std::array<GcPort,gcPorts>& ports) {
    std::array<uint8_t,gcVibrateLen> cmd{};
    cmd[0]=gcVibrate;
    for(int p=0;p<gcPorts;p++) {
        // Wired with motor power only; never a WaveBird port.
        if(!enable[p] || !ports[p].present || !ports[p].wired || ports[p].wavebird ||
           !ports[p].motor) continue;
        cmd[1+p]=1; // Motor pulse on this port.
    }
    return cmd;
}
std::array<uint8_t,gcVibrateLen> GcReport::stopCommand() {
    std::array<uint8_t,gcVibrateLen> cmd{};
    cmd[0]=gcVibrate;
    return cmd;
}

void Vibration::start(uint64_t now) {
    running=true;
    pulse.begin(now);
}
void Vibration::stop() {
    running=false;
    pulse.cancel();
}
bool Vibration::due(uint64_t now) {
    if(!running) return false;
    if(!pulse.due(now)) return false;
    running=false;
    return true;
}

void SensorGate::request(uint64_t now) {
    if(state!=SensorState::Idle) return; // No retry loop on this connection.
    state=SensorState::Requested;
    attempted=true;
    wait.begin(now);
}
void SensorGate::confirm() {
    if(state!=SensorState::Requested) return;
    state=SensorState::Confirmed;
    wait.cancel();
}
void SensorGate::fail() {
    if(state!=SensorState::Requested) return;
    state=SensorState::Failed;
    wait.cancel();
}
void SensorGate::cancel() {
    state=SensorState::Idle;
    attempted=false;
    wait.cancel();
}
bool SensorGate::due(uint64_t now) {
    if(state!=SensorState::Requested) return false;
    if(!wait.due(now)) return false;
    state=SensorState::Failed;
    return true;
}
void SensorGate::reset() {
    state=SensorState::Idle;
    attempted=false;
    wait.cancel();
}
}