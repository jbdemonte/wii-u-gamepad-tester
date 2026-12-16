#pragma once
// Minimal fake WUT SDK for host tests of src/hardware.cpp.
//
// Single file with inline functions and C++17 inline variables: the fake
// headers (padscore/kpad.h, padscore/wpad.h, vpad/input.h, nsyshid/hid.h)
// only include this one, so src/hardware.cpp compiles unchanged with
//   -Itests/hardware -Isrc
// The simulation state lives in namespace fake and is shared by every
// translation unit; tests drive it from tests/hardware/main.cpp.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

// ---- SDK scalar types (only the fields src/hardware.cpp touches) ----
struct Vec3 {
    float x=0, y=0, z=0;
};
struct Vec2 {
    float x=0, y=0;
};
struct Vmat {
    Vec3 x, y, z;
};
struct VAccel {
    Vec3 acc;
};

enum WPADChan : int {
    WPAD_CHAN_0=0,
    WPAD_CHAN_1=1,
    WPAD_CHAN_2=2,
    WPAD_CHAN_3=3,
    WPAD_CHAN_ERROR=255
};
enum KPADChan : int {
    KPAD_CHAN_0=0,
    KPAD_CHAN_1=1,
    KPAD_CHAN_2=2,
    KPAD_CHAN_3=3,
    KPAD_CHAN_ERROR=255
};

using WPADError=int32_t;
using WPADSpeakerCallback=void (*)(WPADChan, WPADError);

enum WENCMode : uint32_t {
    WENC_MODE_RESET=0,
    WENC_MODE_CONTINUE=1
};
struct WENCParams {
    uint32_t opaque=0;
};

// Extension identifiers (values irrelevant to the fake, kept distinct).
enum : int {
    WPAD_EXT_CORE=0x00,
    WPAD_EXT_CLASSIC=2,
    WPAD_EXT_NUNCHUK=1,
    WPAD_EXT_MPLUS=5,
    WPAD_EXT_MPLUS_CLASSIC=7,
    WPAD_EXT_MPLUS_NUNCHUK=6,
    WPAD_EXT_DEV_NOT_FOUND=253,
    WPAD_EXT_PRO_CONTROLLER=31
};
enum : int {
    WPAD_MPLS_MODE_NONE=0,
    WPAD_MPLS_MODE_MPLS_ONLY=4,
    WPAD_MPLS_MODE_MPLS_NUNCHUK=5,
    WPAD_MPLS_MODE_MPLS_CLASSIC=7
};
enum : int {
    WPAD_SPEAKER_CMD_OFF=0,
    WPAD_SPEAKER_CMD_ON=1,
    WPAD_SPEAKER_CMD_MUTE=2,
    WPAD_SPEAKER_CMD_UNMUTE=3,
    WPAD_SPEAKER_CMD_PLAY=4
};
enum : int {
    WPAD_ERROR_NONE=0,
    WPAD_ERROR_NOT_READY=-2,
    WPAD_ERROR_QUEUE_EMPTY=-7,
    WPAD_ERROR_NO_CONTROLLER=-1
};
using WPADExtensionType=int;


constexpr int VPAD_VALID=0;
struct VPADStatus {
    unsigned hold=0;
    Vec2 leftStick{},rightStick{};
    struct { int touched=0,validity=0,x=0,y=0; } tpNormal{};
    VAccel accelerometer{};
    Vec3 gyro{};
    Vec3 angle{};
    Vmat direction{};
    uint8_t battery=0;
};

struct KPadNunchukStatus {
    unsigned hold=0; Vec2 stick{};
    Vec3 acc{};
};
struct KPadMplsStatus {
    Vec3 vel{};
    Vec3 angles{};
    Vmat dir{};
};
struct KPadProStatus {
    unsigned hold=0; Vec2 leftStick{},rightStick{};
    int32_t charging=0, wired=0;
};
struct KPADStatus {
    int error=0;
    unsigned hold=0;
    struct { unsigned hold=0; Vec2 leftStick{},rightStick{}; float leftTrigger=0,rightTrigger=0; } classic{};
    int extensionType=0;
    Vec3 acc{};
    KPadNunchukStatus nunchuk{};
    KPadMplsStatus mplus{};
    KPadProStatus pro{};
    int32_t posValid=0;
    Vec2 pos{};
};

enum : int {
    VPAD_CHAN_0=0
};

enum HIDAttachEvent : int32_t {
    HID_DEVICE_ATTACH=1,
    HID_DEVICE_DETACH=0
};
struct HIDClient {
    int marker=0;
};
struct HIDDevice {
    uint16_t vid=0;
    uint16_t pid=0;
    int interfaceIndex=0;
    void* handle=nullptr;
};
using HIDAttachCallback=int32_t (*)(HIDClient*, HIDDevice*, HIDAttachEvent);
using HIDTransferCallback=void (*)(uint32_t, int32_t, uint8_t*, uint32_t, void*);

// ---------------------------------------------------------------------------
// Simulation state, shared through C++17 inline variables.
// ---------------------------------------------------------------------------
namespace fake {

// --- KPAD simulation ---
inline bool gWorkareaSet=false;
inline int gMplsWorkSize=64;
inline bool gMplsActive[4]={};
inline int gMplsMode[4]={-1,-1,-1,-1};
inline int gEnableMplsCalls[4]={};
inline int gDisableMplsCalls[4]={};
inline int32_t gMplsIntegrated[4]={-1,-1,-1,-1};
inline bool gDpd[4]={};
inline int gEnableDpdCalls[4]={};
inline int gDisableDpdCalls[4]={};

// --- WPAD simulation ---
inline uint8_t gBatteryLevel[4]={0,1,2,3};
inline bool gMotorEnabledGlobal=true;
inline int gMotorOn[4]={};       // 0=untouched, 1=on, 2=off
inline int gMotorCalls[4]={};
inline bool gSpeakerEnabled[4]={};
inline int gSpeakerCalls[4]={};
inline int gSpeakerCmd[4]={};    // last command issued per channel
inline int gSpeakerControlResult[4]={}; // negative: immediate API error
inline std::vector<int> gSpeakerHistory[4];
inline WPADSpeakerCallback gSpeakerCb[4]={};
inline bool gCanSendStream=true;
inline int gSendStreamCalls=0;
inline uint16_t gMaxSentPacket=0;
inline uint32_t gSentBytes=0;
inline int gStreamError=0;       // nonzero: WPADSendStreamData returns it
inline bool gWencFail=false;     // true: WENC reports a shorter sample count
inline std::vector<uint8_t> gSentData;

// --- VPAD (GamePad motor) simulation ---
inline int gGpMotorResult=0;
inline int gGpMotorCalls=0;
inline int gGpMotorBits=0;
inline int gGpMotorStops=0;

// --- nsyshid simulation ---
struct PendingRead {
    uint32_t handle=0;
    uint32_t length=0;
    uint8_t buffer[64]={};
    HIDTransferCallback callback=nullptr;
    void* context=nullptr;
};
struct PendingWrite {
    uint32_t handle=0;
    uint32_t length=0;
    uint8_t data[64]={};
    HIDTransferCallback callback=nullptr;
    void* context=nullptr;
};
inline bool gSetupResult=true;
inline bool gAddClientResult=true;
inline int gSetupCalls=0;
inline int gAddClientCalls=0;
inline int gTeardownCalls=0;
inline int gDelClientCalls=0;
inline bool stoppedBeforeDelete=false;
inline HIDAttachCallback gAttachCb=nullptr;
inline HIDClient* gClient=nullptr;
inline std::vector<PendingRead> gReads;
inline std::vector<PendingWrite> gWrites;

// Fire one pending HID read as a completion (error 0 = success).
inline void completeRead(size_t index, int32_t error) {
    if(index>=gReads.size()) return;
    PendingRead r=gReads[index];
    gReads.erase(gReads.begin()+static_cast<ptrdiff_t>(index));
    if(r.callback) r.callback(r.handle,error,nullptr,0,r.context);
}
// Fire one pending HID write as a completion (error 0 = success).
inline void completeWrite(size_t index, int32_t error) {
    if(index>=gWrites.size()) return;
    PendingWrite w=gWrites[index];
    gWrites.erase(gWrites.begin()+static_cast<ptrdiff_t>(index));
    if(w.callback) w.callback(w.handle,error,w.data,w.length,w.context);
}
// Fire one pending speaker callback.
inline void fireSpeaker(int chan, WPADError error) {
    if(chan<0 || chan>3 || !gSpeakerCb[chan]) return;
    gSpeakerCb[chan](static_cast<WPADChan>(chan),error);
}

} // namespace fake

// ---------------------------------------------------------------------------
// SDK functions, all inline.
// ---------------------------------------------------------------------------
inline int32_t KPADGetMplsWorkSize() { return fake::gMplsWorkSize; }
inline void KPADSetMplsWorkarea(uint8_t* area) {
    (void)area;
    fake::gWorkareaSet=true;
}
// The enable/disable calls only record their effect; the simulated sensor
// state (gMplsActive/gDpd) is changed by the test, like real hardware.
inline int KPADEnableMpls(KPADChan chan, int mode) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    fake::gMplsMode[i]=mode;
    fake::gEnableMplsCalls[i]++;
    return 0;
}
inline int KPADDisableMpls(KPADChan chan) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    fake::gDisableMplsCalls[i]++;
    return 0;
}
inline int KPADGetMplsStatus(KPADChan chan) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3 || !fake::gMplsActive[i]) return WPAD_MPLS_MODE_NONE;
    switch(fake::gMplsMode[i]) {
    case WPAD_MPLS_MODE_MPLS_ONLY:
    case WPAD_MPLS_MODE_MPLS_NUNCHUK:
    case WPAD_MPLS_MODE_MPLS_CLASSIC: return fake::gMplsMode[i];
    default: return WPAD_MPLS_MODE_NONE;
    }
}
inline int KPADEnableDPD(KPADChan chan) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    fake::gEnableDpdCalls[i]++;
    return 0;
}
inline int KPADDisableDPD(KPADChan chan) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    fake::gDisableDpdCalls[i]++;
    return 0;
}

inline uint8_t WPADGetBatteryLevel(WPADChan chan) {
    int i=static_cast<int>(chan);
    return (i>=0 && i<=3)?fake::gBatteryLevel[i]:0;
}
inline int32_t WPADIsMplsIntegrated(WPADChan chan) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    int32_t value=fake::gMplsIntegrated[i];
    return (value==0 || value==1) ? value : -1;
}
inline int WPADIsDpdEnabled(WPADChan chan) {
    int i=static_cast<int>(chan);
    return (i>=0 && i<=3 && fake::gDpd[i])?1:0;
}
inline int WPADIsMotorEnabled() { return fake::gMotorEnabledGlobal?1:0; }
inline int32_t WPADProbe(WPADChan, WPADExtensionType* result) {
    if(result) *result=WPAD_EXT_DEV_NOT_FOUND;
    return WPAD_ERROR_NO_CONTROLLER;
}
inline int WPADControlMotor(WPADChan chan, bool on) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    fake::gMotorOn[i]=on?1:2;
    fake::gMotorCalls[i]++;
    return 0;
}
inline int WPADIsSpeakerEnabled(WPADChan chan) {
    int i=static_cast<int>(chan);
    return (i>=0 && i<=3 && fake::gSpeakerEnabled[i])?1:0;
}
inline int WPADControlSpeaker(WPADChan chan, int command, WPADSpeakerCallback callback) {
    int i=static_cast<int>(chan);
    if(i<0 || i>3) return -1;
    if(fake::gSpeakerControlResult[i]<0) return fake::gSpeakerControlResult[i];
    // A null callback leaves the previous one reachable for a late completion.
    if(callback) fake::gSpeakerCb[i]=callback;
    fake::gSpeakerCalls[i]++;
    fake::gSpeakerCmd[i]=command;
    fake::gSpeakerHistory[i].push_back(command);
    // The fake speaker state flips immediately; the test decides when the
    // asynchronous callback arrives via fake::fireSpeaker().
    if(command==WPAD_SPEAKER_CMD_ON) fake::gSpeakerEnabled[i]=true;
    else if(command==WPAD_SPEAKER_CMD_OFF) fake::gSpeakerEnabled[i]=false;
    return 0;
}
inline int WPADCanSendStreamData(WPADChan chan) {
    (void)chan;
    return fake::gCanSendStream?1:0;
}
inline int WPADSendStreamData(WPADChan chan, const uint8_t* data, uint16_t length) {
    (void)chan;
    if(!fake::gCanSendStream || !data || length==0) return -1;
    if(fake::gStreamError) return fake::gStreamError;
    if(length>fake::gMaxSentPacket) fake::gMaxSentPacket=length;
    fake::gSentBytes+=length;
    fake::gSentData.insert(fake::gSentData.end(),data,data+length);
    fake::gSendStreamCalls++;
    return static_cast<int>(length);
}
// Deterministic stand-in for the WENC encoder: one byte per two samples.
// The return value is the number of LPCM samples consumed, as in WUT.
inline uint32_t WENCGetEncodeData(WENCParams* param, WENCMode mode,
                                  const int16_t* samples, uint32_t count,
                                  uint8_t* out) {
    if(!param || !samples || !out || count==0) return 0;
    if(fake::gWencFail) return count>0?count-1:0;
    if(mode==WENC_MODE_RESET) param->opaque=1;
    uint32_t byte=0;
    for(uint32_t i=0;i+1<count;i+=2,byte++) {
        out[byte]=static_cast<uint8_t>((samples[i]&0x0f)|((samples[i+1]&0x0f)<<4));
    }
    if(count&1) out[byte]=static_cast<uint8_t>(samples[count-1]&0x0f);
    return count;
}

inline int32_t VPADControlMotor(int chan, const uint8_t* pattern, int bits) {
    (void)chan; (void)pattern;
    fake::gGpMotorCalls++;
    fake::gGpMotorBits=bits;
    return fake::gGpMotorResult;
}
inline void VPADStopMotor(int chan) {
    (void)chan;
    fake::gGpMotorStops++;
}

inline int HIDSetup() {
    fake::gSetupCalls++;
    return fake::gSetupResult?0:-1;
}
inline int HIDAddClient(HIDClient* client, HIDAttachCallback callback) {
    if(!fake::gAddClientResult) return -1;
    fake::gAddClientCalls++;
    fake::gClient=client;
    fake::gAttachCb=callback;
    return 0;
}
inline void HIDDelClient(HIDClient* client) {
    (void)client;
    if(!fake::gWrites.empty()) {
        auto& w=fake::gWrites.back();
        fake::stoppedBeforeDelete=w.length==5 && w.data[0]==0x11 &&
            !w.data[1] && !w.data[2] && !w.data[3] && !w.data[4];
    }
    fake::gDelClientCalls++;
    fake::gClient=nullptr;
    fake::gAttachCb=nullptr;
}
inline void HIDTeardown() {
    fake::gTeardownCalls++;
}
inline int HIDRead(uint32_t handle, uint8_t* buffer, uint32_t length,
                   HIDTransferCallback callback, void* context) {
    fake::gReads.push_back({handle,length,{},callback,context});
    (void)buffer;
    return 0;
}
inline int HIDWrite(uint32_t handle, uint8_t* buffer, uint32_t length,
                    HIDTransferCallback callback, void* context) {
    if(length>sizeof(fake::PendingWrite::data)) return -1;
    fake::PendingWrite w{};
    w.handle=handle;
    w.length=length;
    if(buffer && length) std::memcpy(w.data,buffer,length);
    w.callback=callback;
    w.context=context;
    fake::gWrites.push_back(w);
    return 0;
}
