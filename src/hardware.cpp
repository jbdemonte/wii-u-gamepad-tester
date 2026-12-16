#include "hardware.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <limits>
#include <mutex>
#include <new>
#include <nsyshid/hid.h>
#include <type_traits>
#include <utility>

namespace testpad {
namespace {
constexpr uint64_t kMeasureExpiryMs=250;
constexpr uint64_t kPulseMs=300;
constexpr uint64_t kConfirmMs=5000;
constexpr uint64_t kSettleMs=2000;
constexpr uint64_t kHoldMs=3000;
constexpr uint64_t kSpeakerAbandonMs=5000;
constexpr uint16_t kNintendoVid=0x057E;
constexpr uint16_t kGameCubeAdapterPid=0x0337;
constexpr int kGcReportSize=37;
constexpr uint8_t kGcReportId=0x21;
constexpr uint8_t kGcInitCommand=0x13;
constexpr uint8_t kGcRumbleCommand=0x11;
constexpr int kGcReadSlots=4;
constexpr int kGcWriteSlots=8;
// Speaker protocol constants and WENC unit checked against
// /opt/devkitpro/wut/include/padscore/wpad.h in the Docker image:
// OFF=0, ON=1 (Yamaha ADPCM 3000 Hz), MUTE=2, UNMUTE=3, PLAY=4.
// ON then PLAY, each callback checked before streaming, is the implemented
// hypothesis to confirm on hardware. WENC returns LPCM sample count.
constexpr int kToneRate=3000;
constexpr int kToneSamples=1500; // 500 ms at 3000 Hz, less than one second.
constexpr uint32_t kMaxPacket=20;

template<class V> Vec3f readVec3(const V& v) { return {v.x,v.y,v.z}; }
template<class V> Vec2f readVec2(const V& v) { return {v.x,v.y}; }
template<class M> Mat3f readMatrix(const M& dir) {
    return {{{dir.x.x,dir.x.y,dir.x.z},{dir.y.x,dir.y.y,dir.y.z},{dir.z.x,dir.z.y,dir.z.z}}};
}

bool reached(uint64_t now, uint64_t deadline) {
    return static_cast<int64_t>(now-deadline)>=0;
}
bool expired(uint64_t now, uint64_t timestamp, uint64_t delay) {
    return reached(now, timestamp+delay);
}

KPADChan kpadChan(int channelIndex) {
    return static_cast<KPADChan>(static_cast<int>(WPAD_CHAN_0)+channelIndex);
}
WPADChan wpadChan(int channelIndex) {
    return static_cast<WPADChan>(static_cast<int>(WPAD_CHAN_0)+channelIndex);
}

bool isNunchukExtension(int ext) {
    return ext==WPAD_EXT_NUNCHUK || ext==WPAD_EXT_MPLUS_NUNCHUK;
}
bool isClassicExtension(int ext) {
    return ext==WPAD_EXT_CLASSIC || ext==WPAD_EXT_MPLUS_CLASSIC;
}
bool isRemoteExtension(int ext) {
    return ext==WPAD_EXT_CORE || ext==WPAD_EXT_MPLUS;
}
bool isWiimoteExtension(int ext) {
    return isRemoteExtension(ext) || isNunchukExtension(ext) || isClassicExtension(ext);
}
bool isMplsExtension(int ext) {
    return ext==WPAD_EXT_MPLUS || ext==WPAD_EXT_MPLUS_NUNCHUK || ext==WPAD_EXT_MPLUS_CLASSIC;
}
int extensionFamily(int ext) {
    if(isRemoteExtension(ext)) return 1;
    if(isNunchukExtension(ext)) return 2;
    if(isClassicExtension(ext)) return 3;
    return 0;
}
bool isMplsFamilyTransition(int oldExt, int newExt) {
    int a=extensionFamily(oldExt), b=extensionFamily(newExt);
    return a!=0 && a==b;
}
MotionPlusMode modeForExtension(int ext) {
    if(isNunchukExtension(ext)) return MotionPlusMode::Nunchuk;
    if(isClassicExtension(ext)) return MotionPlusMode::Classic;
    if(isRemoteExtension(ext)) return MotionPlusMode::Only;
    return MotionPlusMode::None;
}
bool matchesMplsMode(MotionPlusMode mode, int ext) {
    switch(mode) {
    case MotionPlusMode::Only: return ext==WPAD_EXT_MPLUS;
    case MotionPlusMode::Nunchuk: return ext==WPAD_EXT_MPLUS_NUNCHUK;
    case MotionPlusMode::Classic: return ext==WPAD_EXT_MPLUS_CLASSIC;
    default: return false;
    }
}
int rawMode(MotionPlusMode mode) {
    switch(mode) {
    case MotionPlusMode::Only: return WPAD_MPLS_MODE_MPLS_ONLY;
    case MotionPlusMode::Nunchuk: return WPAD_MPLS_MODE_MPLS_NUNCHUK;
    case MotionPlusMode::Classic: return WPAD_MPLS_MODE_MPLS_CLASSIC;
    default: return 0;
    }
}
MotionPlusMode modeFromRaw(int raw) {
    switch(raw) {
    case WPAD_MPLS_MODE_MPLS_ONLY: return MotionPlusMode::Only;
    case WPAD_MPLS_MODE_MPLS_NUNCHUK: return MotionPlusMode::Nunchuk;
    case WPAD_MPLS_MODE_MPLS_CLASSIC: return MotionPlusMode::Classic;
    default: return MotionPlusMode::None;
    }
}
void enableMpls(KPADChan chan, MotionPlusMode mode) {
    switch(mode) {
    case MotionPlusMode::Only: KPADEnableMpls(chan, WPAD_MPLS_MODE_MPLS_ONLY); break;
    case MotionPlusMode::Nunchuk: KPADEnableMpls(chan, WPAD_MPLS_MODE_MPLS_NUNCHUK); break;
    case MotionPlusMode::Classic: KPADEnableMpls(chan, WPAD_MPLS_MODE_MPLS_CLASSIC); break;
    default: break;
    }
}
int rawActiveMode(int index) {
    return KPADGetMplsStatus(kpadChan(index));
}
void restoreMode(int index,const SensorTestStatus& status) {
    if(status.previous==MotionPlusMode::None) KPADDisableMpls(kpadChan(index));
    else enableMpls(kpadChan(index),status.previous);
}
bool dpdEnabledIndex(int channelIndex) {
    return WPADIsDpdEnabled(wpadChan(channelIndex))!=0;
}

// Optional return values of SDK functions whose declarations differ between
// WUT versions: call and treat a negative result as an immediate error.
const std::array<int16_t,kToneSamples>& toneSamples() {
    static const std::array<int16_t,kToneSamples> data=[] {
        std::array<int16_t,kToneSamples> samples{};
        constexpr double pi=3.14159265358979323846;
        constexpr double duration=double(kToneSamples)/kToneRate;
        for(int i=0;i<kToneSamples;i++) {
            double t=double(i)/kToneRate;
            double phase;
            if(t<duration/2) phase=620.0*t;
            else phase=620.0*(duration/2)+830.0*(t-duration/2);
            double env=1.0;
            double fade=0.015;
            if(t<fade) env=t/fade;
            if(duration-t<fade) env=std::max(0.0,(duration-t)/fade);
            double s=std::sin(2.0*pi*phase);
            samples[static_cast<size_t>(i)]=static_cast<int16_t>(s*env*0.10*32767.0);
        }
        return samples;
    }();
    return data;
}

// VPAD consumes one bit per 1/120 s from a fixed 15-byte pattern.
constexpr uint8_t kGamePadMotorPattern[15]={255,255,255,255,240};
constexpr uint8_t kGamePadMotorBits=36;

enum GcWriteKind : uint8_t { kWriteInit=1, kWriteRumble=2, kWriteStop=3 };

struct GcReadSlot {
    alignas(64) uint8_t buffer[64]{};
    std::atomic<bool> inFlight{false};
    std::atomic<uint32_t> generation{0};
    std::atomic<uint32_t> handle{0};
};
struct GcWriteSlot {
    alignas(64) uint8_t buffer[64]{};
    std::atomic<bool> inFlight{false};
    std::atomic<uint32_t> generation{0};
    std::atomic<uint32_t> handle{0};
    std::atomic<uint8_t> kind{0};
    std::atomic<uint8_t> mask{0};
};

struct GcGlobal {
    HIDClient client{};
    std::mutex reportMutex;
    uint8_t report[kGcReportSize]{};
    uint32_t sequence=0;
    bool hasReport=false;
    std::atomic<bool> registered{false};
    std::atomic<bool> attached{false};
    std::atomic<bool> closing{false};
    std::atomic<uint32_t> handle{0};
    std::atomic<uint32_t> generation{0};
    std::atomic<int32_t> status{static_cast<int32_t>(GameCubeAdapterStatus::Absent)};
    std::atomic<int32_t> lastError{0};
    std::atomic<bool> readPending{false};
    std::atomic<bool> rumblePending{false};
    std::atomic<uint8_t> desiredMask{0};
    std::atomic<uint8_t> sentMask{0};
    std::atomic<uint32_t> nextRetryMs{0};
    GcReadSlot reads[kGcReadSlots]{};
    GcWriteSlot writes[kGcWriteSlots]{};
};
GcGlobal g_gc;

void gcSetStatus(GameCubeAdapterStatus status) {
    g_gc.status.store(static_cast<int32_t>(status),std::memory_order_release);
}
void gcClearSnapshot() {
    std::lock_guard<std::mutex> lock(g_gc.reportMutex);
    g_gc.hasReport=false;
    std::fill(std::begin(g_gc.report),std::end(g_gc.report),uint8_t(0));
}

uint16_t swapBytes16(uint16_t value) {
    return static_cast<uint16_t>((value>>8)|(value<<8));
}
template<typename T>
uint32_t handleValue(T handle) {
    if constexpr (std::is_pointer_v<T>) {
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle));
    } else {
        return static_cast<uint32_t>(handle);
    }
}
bool isOfficialAdapter(const HIDDevice* device) {
    if(!device) return false;
    if(device->interfaceIndex!=0) return false;
    uint16_t vid=device->vid, pid=device->pid;
    // nsyshid exposes the descriptor bytes in Wii U byte order (057e:0337
    // appears as 7e05:3703). Accept the already-normalised identity as well.
    if(swapBytes16(vid)==kNintendoVid && swapBytes16(pid)==kGameCubeAdapterPid) return true;
    return vid==kNintendoVid && pid==kGameCubeAdapterPid;
}

void gcReadCallback(uint32_t, int32_t error, uint8_t* buffer, uint32_t transferred, void* context);
void gcWriteCallback(uint32_t, int32_t error, uint8_t*, uint32_t, void* context);
int32_t gcAttachCallback(HIDClient*, HIDDevice*, HIDAttachEvent);

GcWriteSlot* gcAcquireWriteSlot() {
    for(auto& slot : g_gc.writes) {
        bool expected=false;
        if(slot.inFlight.compare_exchange_strong(expected,true,std::memory_order_acq_rel)) {
            return &slot;
        }
    }
    return nullptr;
}

bool gcSubmitWrite(uint8_t kind, const uint8_t* data, uint8_t length,
                   uint8_t mask, uint32_t handle, uint32_t generation) {
    GcWriteSlot* slot=gcAcquireWriteSlot();
    if(!slot) return false;
    slot->generation.store(generation,std::memory_order_release);
    slot->handle.store(handle,std::memory_order_release);
    slot->kind.store(kind,std::memory_order_relaxed);
    slot->mask.store(mask,std::memory_order_relaxed);
    std::fill(std::begin(slot->buffer),std::end(slot->buffer),uint8_t(0));
    std::memcpy(slot->buffer,data,length);
    int rc=HIDWrite(handle,slot->buffer,static_cast<uint32_t>(length),
                        &gcWriteCallback,slot);
    if(rc!=0) {
        slot->inFlight.store(false,std::memory_order_release);
        if(generation==g_gc.generation.load(std::memory_order_acquire)) {
            g_gc.lastError.store(rc,std::memory_order_release);
            gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        }
        return false;
    }
    return true;
}

bool gcSubmitStop(uint32_t handle, uint32_t generation) {
    const uint8_t command[5]={kGcRumbleCommand,0,0,0,0};
    return gcSubmitWrite(kWriteStop,command,5,0,handle,generation);
}

void gcMaybeSubmitRead() {
    auto& g=g_gc;
    if(!g.registered.load(std::memory_order_acquire) ||
       !g.attached.load(std::memory_order_acquire) ||
       g.closing.load(std::memory_order_acquire)) return;
    if(g.readPending.exchange(true,std::memory_order_acq_rel)) return;
    uint32_t generation=g.generation.load(std::memory_order_acquire);
    uint32_t handle=g.handle.load(std::memory_order_acquire);
    if(handle==0 || !g.attached.load(std::memory_order_acquire) ||
       generation!=g.generation.load(std::memory_order_acquire)) {
        if(generation==g.generation.load(std::memory_order_acquire)) {
            g.readPending.store(false,std::memory_order_release);
        }
        return;
    }
    GcReadSlot* slot=nullptr;
    for(auto& candidate : g.reads) {
        bool expected=false;
        if(candidate.inFlight.compare_exchange_strong(expected,true,std::memory_order_acq_rel)) {
            slot=&candidate;
            break;
        }
    }
    if(!slot) {
        if(generation==g.generation.load(std::memory_order_acquire)) {
            g.readPending.store(false,std::memory_order_release);
        }
        return;
    }
    slot->generation.store(generation,std::memory_order_release);
    slot->handle.store(handle,std::memory_order_release);
    std::fill(std::begin(slot->buffer),std::end(slot->buffer),uint8_t(0));
    int rc=HIDRead(handle,slot->buffer,static_cast<uint32_t>(kGcReportSize),
                       &gcReadCallback,slot);
    if(rc!=0) {
        slot->inFlight.store(false,std::memory_order_release);
        if(generation==g.generation.load(std::memory_order_acquire)) {
            g.readPending.store(false,std::memory_order_release);
            g.lastError.store(rc,std::memory_order_release);
            gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        }
    }
}

void gcMaybeSendRumble() {
    auto& g=g_gc;
    if(!g.registered.load(std::memory_order_acquire) ||
       !g.attached.load(std::memory_order_acquire) ||
       g.closing.load(std::memory_order_acquire)) return;
    bool expected=false;
    if(!g.rumblePending.compare_exchange_strong(expected,true,std::memory_order_acq_rel)) return;
    uint32_t generation=g.generation.load(std::memory_order_acquire);
    uint32_t handle=g.handle.load(std::memory_order_acquire);
    if(handle==0 || !g.attached.load(std::memory_order_acquire) ||
       generation!=g.generation.load(std::memory_order_acquire)) {
        if(generation==g.generation.load(std::memory_order_acquire)) {
            g.rumblePending.store(false,std::memory_order_release);
        }
        return;
    }
    uint8_t mask=g.desiredMask.load(std::memory_order_acquire);
    const uint8_t command[5]={
        kGcRumbleCommand,
        static_cast<uint8_t>((mask&0x01)?1:0),
        static_cast<uint8_t>((mask&0x02)?1:0),
        static_cast<uint8_t>((mask&0x04)?1:0),
        static_cast<uint8_t>((mask&0x08)?1:0)
    };
    if(!gcSubmitWrite(kWriteRumble,command,5,mask,handle,generation)) {
        if(generation==g.generation.load(std::memory_order_acquire)) {
            g.rumblePending.store(false,std::memory_order_release);
            if(mask) g.desiredMask.store(0,std::memory_order_release);
        }
    }
}

void gcReadCallback(uint32_t, int32_t error, uint8_t* buffer, uint32_t transferred, void* context) {
    auto* slot=static_cast<GcReadSlot*>(context);
    if(!slot) return;
    uint32_t generation=slot->generation.load(std::memory_order_acquire);
    uint32_t handle=slot->handle.load(std::memory_order_acquire);
    uint8_t report[kGcReportSize]{};
    bool accepted=false;
    const uint8_t* data=buffer?buffer:slot->buffer;
    if(error==0 && data && transferred==static_cast<uint32_t>(kGcReportSize) &&
       data[0]==kGcReportId) {
        std::memcpy(report,data,static_cast<size_t>(kGcReportSize));
        accepted=true;
    }
    slot->inFlight.store(false,std::memory_order_release);
    auto& g=g_gc;
    if(!g.registered.load(std::memory_order_acquire) ||
       g.closing.load(std::memory_order_acquire) ||
       !g.attached.load(std::memory_order_acquire) ||
       generation!=g.generation.load(std::memory_order_acquire) ||
       handle!=g.handle.load(std::memory_order_acquire)) return;
    g.readPending.store(false,std::memory_order_release);
    if(error!=0) {
        g.lastError.store(error,std::memory_order_release);
        gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        g.nextRetryMs.store(0,std::memory_order_release);
        return;
    }
    if(accepted) {
        {
            std::lock_guard<std::mutex> lock(g.reportMutex);
            if(generation!=g.generation.load() || g.closing.load() || !g.attached.load()) return;
            std::memcpy(g.report,report,static_cast<size_t>(kGcReportSize));
            g.hasReport=true;
            g.sequence++;
        }
        g.lastError.store(0,std::memory_order_release);
        gcSetStatus(GameCubeAdapterStatus::Ready);
    }
    gcMaybeSubmitRead();
}

void gcWriteCallback(uint32_t, int32_t error, uint8_t*, uint32_t, void* context) {
    auto* slot=static_cast<GcWriteSlot*>(context);
    if(!slot) return;
    uint32_t generation=slot->generation.load(std::memory_order_acquire);
    uint32_t handle=slot->handle.load(std::memory_order_acquire);
    uint8_t kind=slot->kind.load(std::memory_order_acquire);
    uint8_t mask=slot->mask.load(std::memory_order_acquire);
    slot->inFlight.store(false,std::memory_order_release);
    auto& g=g_gc;
    if(generation!=g.generation.load(std::memory_order_acquire) ||
       handle!=g.handle.load(std::memory_order_acquire) ||
       !g.attached.load(std::memory_order_acquire)) return;
    if(error!=0) {
        g.lastError.store(error,std::memory_order_release);
        gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        if(kind==kWriteRumble) {
            if(mask) g.desiredMask.store(0,std::memory_order_release);
            g.rumblePending.store(false,std::memory_order_release);
        }
        return;
    }
    if(kind==kWriteInit) {
        g.lastError.store(0,std::memory_order_release);
        if(static_cast<GameCubeAdapterStatus>(g.status.load(std::memory_order_acquire))!=
           GameCubeAdapterStatus::Inaccessible) {
            gcSetStatus(GameCubeAdapterStatus::Ready);
        }
    } else if(kind==kWriteRumble) {
        g.sentMask.store(mask,std::memory_order_release);
        g.rumblePending.store(false,std::memory_order_release);
        if(!g.closing.load(std::memory_order_acquire) &&
           g.desiredMask.load(std::memory_order_acquire)!=mask) {
            gcMaybeSendRumble();
        }
    }
}

int32_t gcAttachCallback(HIDClient*, HIDDevice* device, HIDAttachEvent event) {
    auto& g=g_gc;
    if(event==HID_DEVICE_ATTACH) {
        if(!device || g.closing.load(std::memory_order_acquire)) return 0;
        if(!isOfficialAdapter(device)) return 0;
        uint32_t handle=handleValue(device->handle);
        if(handle==0) {
            g.lastError.store(-1,std::memory_order_release);
            gcSetStatus(GameCubeAdapterStatus::Inaccessible);
            return 0;
        }
        if(g.attached.load(std::memory_order_acquire)) return 0;
        uint32_t generation=g.generation.fetch_add(1,std::memory_order_acq_rel)+1;
        g.handle.store(handle,std::memory_order_release);
        g.attached.store(true,std::memory_order_release);
        g.readPending.store(false,std::memory_order_release);
        g.rumblePending.store(false,std::memory_order_release);
        g.desiredMask.store(0,std::memory_order_release);
        g.sentMask.store(0,std::memory_order_release);
        g.lastError.store(0,std::memory_order_release);
        g.nextRetryMs.store(0,std::memory_order_release);
        gcSetStatus(GameCubeAdapterStatus::Ready);
        gcClearSnapshot();
        const uint8_t init[1]={kGcInitCommand};
        if(gcSubmitWrite(kWriteInit,init,1,0,handle,generation)) {
            gcSetStatus(GameCubeAdapterStatus::Ready);
            gcMaybeSubmitRead();
        } else {
            g.lastError.store(-2,std::memory_order_release);
            gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        }
        return HID_DEVICE_ATTACH;
    } else if(event==HID_DEVICE_DETACH) {
        bool matches=!device || isOfficialAdapter(device);
        if(device && !matches) return 0;
        uint32_t handle=device ? handleValue(device->handle) : 0;
        if(g.attached.load(std::memory_order_acquire) &&
           (!device || handle==g.handle.load(std::memory_order_acquire))) {
            g.generation.fetch_add(1,std::memory_order_acq_rel);
            g.attached.store(false,std::memory_order_release);
            g.handle.store(0,std::memory_order_release);
            g.readPending.store(false,std::memory_order_release);
            g.rumblePending.store(false,std::memory_order_release);
            g.desiredMask.store(0,std::memory_order_release);
            g.sentMask.store(0,std::memory_order_release);
            g.nextRetryMs.store(0,std::memory_order_release);
            g.lastError.store(0,std::memory_order_release);
            gcClearSnapshot();
            gcSetStatus(GameCubeAdapterStatus::Absent);
        }
    }
    return 0;
}

void gcStart() {
    auto& g=g_gc;
    g.closing.store(false,std::memory_order_release);
    g.attached.store(false,std::memory_order_release);
    g.handle.store(0,std::memory_order_release);
    g.generation.fetch_add(1,std::memory_order_acq_rel);
    g.readPending.store(false,std::memory_order_release);
    g.rumblePending.store(false,std::memory_order_release);
    g.desiredMask.store(0,std::memory_order_release);
    g.sentMask.store(0,std::memory_order_release);
    g.nextRetryMs.store(0,std::memory_order_release);
    g.lastError.store(0,std::memory_order_release);
    gcSetStatus(GameCubeAdapterStatus::Absent);
    gcClearSnapshot();
    g.client=HIDClient{};
    if(HIDSetup()<0) { gcSetStatus(GameCubeAdapterStatus::Inaccessible); return; }
    g.registered.store(true,std::memory_order_release);
    if(HIDAddClient(&g.client,&gcAttachCallback)<0) {
        g.registered=false;
        gcSetStatus(GameCubeAdapterStatus::Inaccessible);
        HIDTeardown();
    }
}

void gcStop() {
    auto& g=g_gc;
    g.closing.store(true,std::memory_order_release);
    g.desiredMask.store(0,std::memory_order_release);
    if(g.attached.load(std::memory_order_acquire)) {
        uint32_t handle=g.handle.load(std::memory_order_acquire);
        uint32_t generation=g.generation.load(std::memory_order_acquire);
        if(handle!=0) gcSubmitStop(handle,generation);
    }
    if(g.registered.load(std::memory_order_acquire)) {
        HIDDelClient(&g.client);
        g.registered.store(false,std::memory_order_release);
    }
    g.generation.fetch_add(1,std::memory_order_acq_rel);
    g.attached.store(false,std::memory_order_release);
    g.handle.store(0,std::memory_order_release);
    g.readPending.store(false,std::memory_order_release);
    g.rumblePending.store(false,std::memory_order_release);
    g.desiredMask.store(0,std::memory_order_release);
    g.sentMask.store(0,std::memory_order_release);
    g.nextRetryMs.store(0,std::memory_order_release);
    g.lastError.store(0,std::memory_order_release);
    gcSetStatus(GameCubeAdapterStatus::Absent);
    gcClearSnapshot();
    HIDTeardown();
}

void gcSuspend() {
    auto& g=g_gc;
    if(g.attached.load(std::memory_order_acquire) && !g.closing.load(std::memory_order_acquire)) {
        uint32_t handle=g.handle.load(std::memory_order_acquire);
        uint32_t generation=g.generation.load(std::memory_order_acquire);
        g.desiredMask.store(0,std::memory_order_release);
        if(handle!=0) gcSubmitStop(handle,generation);
        g.generation.fetch_add(1,std::memory_order_acq_rel);
        g.readPending.store(false,std::memory_order_release);
        g.rumblePending.store(false,std::memory_order_release);
        g.desiredMask.store(0,std::memory_order_release);
        g.sentMask.store(0,std::memory_order_release);
        g.nextRetryMs.store(0,std::memory_order_release);
    }
    gcClearSnapshot();
}

void gcPoll(uint64_t nowMs) {
    auto& g=g_gc;
    if(!g.registered.load(std::memory_order_acquire) ||
       !g.attached.load(std::memory_order_acquire) ||
       g.closing.load(std::memory_order_acquire)) return;
    if(!g.readPending.load(std::memory_order_acquire)) {
        const auto retry=g.nextRetryMs.load(std::memory_order_acquire);
        if(!retry || int32_t(uint32_t(nowMs)-retry)>=0) {
            if(static_cast<GameCubeAdapterStatus>(g.status.load(std::memory_order_acquire))==
               GameCubeAdapterStatus::Inaccessible) {
                g.nextRetryMs.store(nowMs+100,std::memory_order_release);
            }
            gcMaybeSubmitRead();
        }
    }
    if(g.desiredMask.load(std::memory_order_acquire)!=g.sentMask.load(std::memory_order_acquire) &&
       !g.rumblePending.load(std::memory_order_acquire)) {
        gcMaybeSendRumble();
    }
}

void gcRequestRumble(uint8_t mask) {
    g_gc.desiredMask.store(mask,std::memory_order_release);
    // A delayed completion of the ON write must not delay the OFF command.
    if(!mask && g_gc.rumblePending.load() && g_gc.attached.load() && !g_gc.closing.load()) {
        gcSubmitStop(g_gc.handle.load(),g_gc.generation.load());
        return;
    }
    gcMaybeSendRumble();
}

// ---- Wiimote speaker callback slots (static, late callbacks are harmless) ----
struct SpeakerCallbackSlot {
    std::atomic<bool> inFlight{false};
    std::atomic<bool> done{false};
    std::atomic<int32_t> error{0};
};
SpeakerCallbackSlot g_speakerSlots[4];

void wpadSpeakerCallback(WPADChan chan, WPADError error) {
    int index=static_cast<int>(chan)-static_cast<int>(WPAD_CHAN_0);
    if(index<0 || index>=4) return;
    auto& slot=g_speakerSlots[index];
    slot.error.store(static_cast<int32_t>(error),std::memory_order_relaxed);
    slot.done.store(true,std::memory_order_release);
    slot.inFlight.store(false,std::memory_order_release);
}

template<typename Cmd>
int issueSpeakerCommand(int index, WPADChan chan, Cmd cmd) {
    if(index<0 || index>=4) return -1;
    auto& slot=g_speakerSlots[index];
    bool expected=false;
    if(!slot.inFlight.compare_exchange_strong(expected,true,std::memory_order_acq_rel)) {
        return -1;
    }
    slot.error.store(0,std::memory_order_relaxed);
    slot.done.store(false,std::memory_order_relaxed);
    int rc=WPADControlSpeaker(chan,cmd,&wpadSpeakerCallback);
    if(rc<0) {
        if(!slot.done.load(std::memory_order_acquire)) {
            slot.inFlight.store(false,std::memory_order_release);
        }
    }
    return rc;
}

// MotionPlus work area: allocated once and deliberately kept allocated after
// Hardware::shutdown(), until KPADShutdown() and process exit.
uint8_t* g_mplsWork=nullptr;
[[maybe_unused]] uint8_t* g_mplsWorkBase=nullptr;
uint32_t g_mplsWorkSize=0;

} // namespace

struct Hardware::Impl {
    enum class SpeakerCommand : uint8_t { None, On, Play, Off };
    struct Channel {
        bool extKnown=false;
        int extensionType=0;
        uint32_t connection=0;
        PadMeasurements pad;
        BatteryStatus battery;

        SensorTestStatus mpls;
        uint32_t mplsConnection=0;
        SensorTestStatus ir;
        uint32_t irConnection=0;

        // Sensor arbiter state (one desired sensor per channel/connection).
        SensorKind desiredSensor=SensorKind::None;
        uint32_t desiredConnection=0;
        SensorKind activeSensor=SensorKind::None;
        bool sensorBlocked=false;
        struct RestoreWait {
            bool active=false;
            uint64_t pendingUntil=0;
            uint32_t connection=0;
            MotionPlusMode mplsPrevious=MotionPlusMode::None;
            bool mplsWait=false;
            bool irWait=false;
            uint64_t startedMs=0;
            uint64_t deadlineMs=0;
        } restore;
        uint64_t settleUntil=0; // Late notices after a MotionPlus switch.
        bool held=false;        // Readings set aside since the last accepted one.

        SpeakerStatus speaker;
        uint32_t speakerConnection=0;
        SpeakerCommand speakerCommand=SpeakerCommand::None;
        bool speakerExplicitStop=false;
        bool speakerWantDisable=false;
        bool speakerFailedFlag=false;
        int32_t speakerFailureError=0;
        bool speakerOrphanOn=false;
        uint32_t speakerOrphanConnection=0;
        uint64_t speakerDeadline=0;
        uint64_t speakerOverallDeadline=0;
        uint64_t offAfterMs=0;
        uint64_t streamStartMs=0;
        uint64_t nextPacketMs=0;
        uint32_t sentSamples=0;
        uint32_t samplePos=0;
        uint32_t encodedLen=0;
        uint32_t encodedPos=0;
        uint32_t chunkSamples=0;
        uint32_t chunkBytes=0;
        uint8_t encoded[128]{};
        WENCParams wenc{};
        bool wencStarted=false;
        bool streamComplete=false;
    };
    Channel channels[4];
    GamePadMeasurements gamepad;
    BatteryStatus gamepadBattery;
    bool initialized=false;
    bool mplsWorkOk=false;
    bool hidStarted=false;
    uint64_t nowMs=0;
    struct VibrationState {
        bool active=false;
        int source=-1;
        uint64_t deadlineMs=0;
    } vibration;
    struct GcVibrationState {
        bool active=false;
        uint8_t mask=0;
        uint64_t deadlineMs=0;
    } gcVibration;

    void updateCapabilities(int index);
    void clearStream(int index);
    void resetSpeakerState(int index);
    void abandonSpeakerForSuspend(int index, uint64_t now, bool sendOff);
    void startSpeakerDisable(int index, uint64_t now, bool explicitStop, bool failed);
    void tickSpeaker(int index, uint64_t now);
    void streamSpeaker(int index, uint64_t now, bool& finished, bool& failed);
    void stopSpeakerLoss(int index);
    void restoreSensorModes(int index, bool allowSdk);
    void resetChannelLoss(int index, bool restore);
    void stopVibrationForChannel(int index);
    void clearChannelMeasurements(int index);
    void invalidateChannel(int index, bool restore);
};

void Hardware::Impl::updateCapabilities(int index) {
    auto& ch=channels[index];
    if(ch.mpls.phase==SensorPhase::Idle) {
        ch.mpls.supported=mplsWorkOk && ch.extKnown &&
            ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
            modeForExtension(ch.extensionType)!=MotionPlusMode::None;
    }
    if(ch.ir.phase==SensorPhase::Idle) {
        ch.ir.supported=ch.extKnown && isWiimoteExtension(ch.extensionType);
    }
}

void Hardware::Impl::clearStream(int index) {
    auto& ch=channels[index];
    ch.samplePos=0;
    ch.encodedLen=0;
    ch.encodedPos=0;
    ch.chunkSamples=0;
    ch.chunkBytes=0;
    ch.nextPacketMs=0;
    ch.wenc=WENCParams{};
    ch.wencStarted=false;
    ch.sentSamples=0;
    ch.streamStartMs=0;
    ch.offAfterMs=0;
    ch.streamComplete=false;
}

void Hardware::Impl::resetSpeakerState(int index) {
    auto& ch=channels[index];
    clearStream(index);
    ch.speaker=SpeakerStatus{};
    ch.speakerConnection=0;
    ch.speakerCommand=SpeakerCommand::None;
    ch.speakerExplicitStop=false;
    ch.speakerWantDisable=false;
    ch.speakerFailedFlag=false;
    ch.speakerFailureError=0;
    ch.speakerOrphanOn=false;
    ch.speakerOrphanConnection=0;
    ch.speakerDeadline=0;
    ch.speakerOverallDeadline=0;
}

void Hardware::Impl::stopSpeakerLoss(int index) {
    resetSpeakerState(index);
}

void Hardware::Impl::abandonSpeakerForSuspend(int index, uint64_t now, bool sendOff) {
    auto& ch=channels[index];
    auto& slot=g_speakerSlots[index];
    const bool pendingOn=ch.speakerCommand==SpeakerCommand::On ||
                         ch.speakerCommand==SpeakerCommand::Play ||
                         ch.speakerOrphanOn;
    if(sendOff && (ch.speaker.owned || pendingOn) && ch.extKnown &&
       ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND && ch.connection==ch.speakerConnection) {
        if(!slot.inFlight.load(std::memory_order_acquire))
            issueSpeakerCommand(index,wpadChan(index),WPAD_SPEAKER_CMD_OFF);
        else if(pendingOn)
            WPADControlSpeaker(wpadChan(index),WPAD_SPEAKER_CMD_OFF,nullptr);
    }
    (void)now;
    resetSpeakerState(index);
}

void Hardware::Impl::startSpeakerDisable(int index, uint64_t now, bool explicitStop, bool failed) {
    auto& ch=channels[index];
    auto& slot=g_speakerSlots[index];
    clearStream(index);
    ch.speakerExplicitStop=explicitStop;
    ch.speakerFailedFlag=failed;
    if(failed) {
        if(ch.speaker.error==0) ch.speaker.error=-1;
        ch.speakerFailureError=ch.speaker.error;
    } else {
        ch.speakerFailureError=0;
    }
    if(!ch.speaker.owned || !ch.extKnown ||
       ch.extensionType==WPAD_EXT_DEV_NOT_FOUND ||
       ch.connection!=ch.speakerConnection) {
        ch.speaker.owned=false;
        ch.speakerCommand=SpeakerCommand::None;
        ch.speakerWantDisable=false;
        if(failed) {
            ch.speaker.phase=SpeakerPhase::Failed;
            if(ch.speaker.error==0) ch.speaker.error=ch.speakerFailureError;
            ch.speaker.lastCode=ch.speaker.error;
        } else {
            ch.speaker.phase=explicitStop?SpeakerPhase::Idle:SpeakerPhase::Done;
        }
        return;
    }
    ch.speakerDeadline=now+kSpeakerAbandonMs;
    if(slot.inFlight.load(std::memory_order_acquire) ||
       ch.speakerCommand!=SpeakerCommand::None) {
        ch.speakerWantDisable=true;
        ch.speaker.phase=SpeakerPhase::Stopping;
        return;
    }
    ch.speakerWantDisable=false;
    ch.speaker.phase=SpeakerPhase::Stopping;
    if(!failed) ch.speaker.step=SpeakerStep::OffRequested;
    ch.speakerCommand=SpeakerCommand::Off;
    int rc=issueSpeakerCommand(index,wpadChan(index),WPAD_SPEAKER_CMD_OFF);
    if(rc<0) {
        ch.speakerCommand=SpeakerCommand::None;
        ch.speaker.phase=SpeakerPhase::Failed;
        ch.speaker.owned=false;
        ch.speaker.error=rc;
        ch.speaker.lastCode=rc;
    }
}

void Hardware::Impl::streamSpeaker(int index, uint64_t now, bool& finished, bool& failed) {
    auto& ch=channels[index];
    const auto& tone=toneSamples();
    for(int guard=0;guard<4;guard++) {
        if(ch.encodedPos>=ch.encodedLen) {
            if(ch.samplePos>=static_cast<uint32_t>(kToneSamples)) {
                finished=true;
                return;
            }
            uint32_t remain=static_cast<uint32_t>(kToneSamples)-ch.samplePos;
            uint32_t count=std::min<uint32_t>(40,remain);
            WENCMode mode=ch.wencStarted?WENC_MODE_CONTINUE:WENC_MODE_RESET;
            // WENCGetEncodeData returns the number of LPCM samples consumed.
            uint32_t consumed=WENCGetEncodeData(&ch.wenc,mode,&tone[ch.samplePos],count,ch.encoded);
            if(consumed!=count) {
                failed=true;
                return;
            }
            const uint32_t encoded=(count+1)/2;
            ch.encodedLen=encoded;
            ch.encodedPos=0;
            ch.chunkSamples=count;
            ch.chunkBytes=encoded;
            ch.wencStarted=true;
            ch.samplePos+=count;
        }
        if(now<ch.nextPacketMs) return;
        if(WPADCanSendStreamData(wpadChan(index))==0) return;
        uint32_t remain=ch.encodedLen-ch.encodedPos;
        uint32_t packet=std::min<uint32_t>(kMaxPacket,remain);
        int rc=WPADSendStreamData(wpadChan(index),ch.encoded+ch.encodedPos,
                              static_cast<uint16_t>(packet));
        if(rc<0) {
            failed=true;
            ch.speaker.lastCode=rc;
            return;
        }
        ch.encodedPos+=packet;
        uint32_t packetSamples=ch.chunkSamples;
        if(packet!=ch.chunkBytes && ch.chunkBytes>0) {
            const uint64_t scaled=static_cast<uint64_t>(packet)*ch.chunkSamples;
            packetSamples=static_cast<uint32_t>(
                std::min<uint64_t>(ch.chunkSamples,(scaled+ch.chunkBytes-1)/ch.chunkBytes));
        }
        if(packetSamples==0) packetSamples=1;
        ch.speaker.packetsSent++;
        ch.sentSamples+=packetSamples;
        const uint64_t dueMs=ch.streamStartMs+
            (static_cast<uint64_t>(ch.sentSamples)*1000ULL+static_cast<uint64_t>(kToneRate)-1)/
                static_cast<uint64_t>(kToneRate);
        ch.nextPacketMs=std::max(ch.nextPacketMs+1,dueMs);
        const uint64_t packetDurationMs=
            (static_cast<uint64_t>(packetSamples)*1000ULL+static_cast<uint64_t>(kToneRate)-1)/
                static_cast<uint64_t>(kToneRate);
        // Wait at least the duration of the last packet before the normal OFF.
        ch.offAfterMs=now+std::max<uint64_t>(1,packetDurationMs);
    }
    if(ch.samplePos>=static_cast<uint32_t>(kToneSamples) && ch.encodedPos>=ch.encodedLen) {
        finished=true;
    }
}

void Hardware::Impl::tickSpeaker(int index, uint64_t now) {
    auto& ch=channels[index];
    auto& slot=g_speakerSlots[index];
    if(ch.speakerCommand==SpeakerCommand::None && !ch.speakerOrphanOn &&
       !slot.inFlight.load(std::memory_order_acquire) &&
       slot.done.load(std::memory_order_acquire)) {
        slot.done.store(false,std::memory_order_relaxed);
    }
    if(ch.speakerOrphanOn && !slot.inFlight.load(std::memory_order_acquire) &&
       slot.done.load(std::memory_order_acquire)) {
        int32_t error=slot.error.load(std::memory_order_relaxed);
        slot.done.store(false,std::memory_order_relaxed);
        uint32_t orphanConnection=ch.speakerOrphanConnection;
        ch.speakerOrphanOn=false;
        if(error==0 && ch.extKnown && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
           ch.connection==orphanConnection &&
           WPADIsSpeakerEnabled(wpadChan(index))!=0) {
            issueSpeakerCommand(index,wpadChan(index),WPAD_SPEAKER_CMD_OFF);
        }
    }
    if(ch.speakerCommand!=SpeakerCommand::None &&
       !slot.inFlight.load(std::memory_order_acquire) &&
       slot.done.load(std::memory_order_acquire)) {
        int32_t error=slot.error.load(std::memory_order_relaxed);
        slot.done.store(false,std::memory_order_relaxed);
        const SpeakerCommand cmd=ch.speakerCommand;
        ch.speakerCommand=SpeakerCommand::None;
        ch.speaker.lastCode=error;
        if(cmd==SpeakerCommand::On) {
            if(error==0 && ch.extKnown && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
               ch.connection==ch.speakerConnection) {
                ch.speaker.owned=true;
                ch.speaker.error=0;
                ch.speaker.step=SpeakerStep::OnConfirmed;
                if(ch.speakerExplicitStop) {
                    startSpeakerDisable(index,now,true,false);
                } else if(reached(now,ch.speakerDeadline)) {
                    ch.speaker.error=-4;
                    ch.speaker.lastCode=-4;
                    startSpeakerDisable(index,now,false,true);
                } else {
                    ch.speaker.phase=SpeakerPhase::Starting;
                    ch.speaker.step=SpeakerStep::PlayRequested;
                    ch.speakerCommand=SpeakerCommand::Play;
                    int rc=issueSpeakerCommand(index,wpadChan(index),WPAD_SPEAKER_CMD_PLAY);
                    ch.speaker.lastCode=rc<0?rc:0;
                    if(rc<0) {
                        ch.speakerCommand=SpeakerCommand::None;
                        ch.speaker.error=rc;
                        ch.speaker.lastCode=rc;
                        startSpeakerDisable(index,now,false,true);
                    }
                }
            } else {
                ch.speaker.phase=SpeakerPhase::Failed;
                ch.speaker.owned=false;
                ch.speaker.error=error!=0?error:-3;
                ch.speaker.lastCode=ch.speaker.error;
            }
        } else if(cmd==SpeakerCommand::Play) {
            if(error==0 && ch.extKnown && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
               ch.connection==ch.speakerConnection) {
                ch.speaker.owned=true;
                ch.speaker.error=0;
                ch.speaker.step=SpeakerStep::PlayConfirmed;
                if(ch.speaker.phase==SpeakerPhase::Stopping || ch.speakerWantDisable ||
                   ch.speakerExplicitStop) {
                    startSpeakerDisable(index,now,ch.speakerExplicitStop,ch.speakerFailedFlag);
                } else if(reached(now,ch.speakerDeadline)) {
                    ch.speaker.error=-4;
                    ch.speaker.lastCode=-4;
                    startSpeakerDisable(index,now,false,true);
                } else {
                    clearStream(index);
                    ch.speaker.phase=SpeakerPhase::Playing;
                    ch.speaker.step=SpeakerStep::Streaming;
                    ch.speakerDeadline=std::min(ch.speakerOverallDeadline,now+950);
                    ch.streamStartMs=now;
                    ch.nextPacketMs=now;
                }
            } else {
                ch.speaker.owned=true;
                ch.speaker.error=error!=0?error:-10;
                ch.speaker.lastCode=ch.speaker.error;
                startSpeakerDisable(index,now,false,true);
            }
        } else if(cmd==SpeakerCommand::Off) {
            if(ch.speaker.phase==SpeakerPhase::Stopping) {
                if(error==0) {
                    ch.speaker.owned=false;
                    ch.speakerWantDisable=false;
                    if(!ch.speakerFailedFlag) ch.speaker.step=SpeakerStep::OffConfirmed;
                    if(ch.speakerFailedFlag) {
                        ch.speaker.phase=SpeakerPhase::Failed;
                        ch.speaker.error=ch.speakerFailureError!=0?ch.speakerFailureError:0;
                        ch.speaker.lastCode=ch.speaker.error;
                    } else {
                        ch.speaker.error=0;
                        ch.speaker.lastCode=0;
                        ch.speaker.phase=ch.speakerExplicitStop?
                            SpeakerPhase::Idle:SpeakerPhase::Done;
                    }
                } else {
                    ch.speaker.phase=SpeakerPhase::Failed;
                    ch.speaker.error=error;
                    ch.speaker.lastCode=error;
                    ch.speaker.owned=false;
                    ch.speakerWantDisable=false;
                }
            }
        }
    }
    if(ch.speaker.phase==SpeakerPhase::Starting &&
       ch.speakerCommand!=SpeakerCommand::None &&
       reached(now,ch.speakerDeadline)) {
        if(ch.speakerCommand==SpeakerCommand::Play && ch.speaker.owned) {
            // The overall 5 s deadline includes startup commands. The callback
            // slot may still be occupied by the unanswered PLAY request, so
            // attempt the OFF command directly and fail now.
            ch.speakerCommand=SpeakerCommand::None;
            clearStream(index);
            ch.speaker.error=-4;
            ch.speaker.lastCode=-4;
            ch.speakerWantDisable=false;
            if(ch.extKnown && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
               ch.connection==ch.speakerConnection) {
                int rc=WPADControlSpeaker(wpadChan(index),WPAD_SPEAKER_CMD_OFF,nullptr);
                if(rc<0) ch.speaker.lastCode=rc;
            }
            ch.speaker.phase=SpeakerPhase::Failed;
            ch.speaker.owned=false;
        } else {
            ch.speakerCommand=SpeakerCommand::None;
            ch.speaker.phase=SpeakerPhase::Failed;
            ch.speaker.owned=false;
            ch.speaker.error=-4;
            ch.speaker.lastCode=-4;
            ch.speakerOrphanOn=true;
            ch.speakerOrphanConnection=ch.speakerConnection;
        }
    }
    if(ch.speaker.phase==SpeakerPhase::Stopping) {
        if(reached(now,ch.speakerDeadline)) {
            ch.speaker.phase=SpeakerPhase::Failed;
            ch.speakerWantDisable=false;
            ch.speakerCommand=SpeakerCommand::None;
            ch.speaker.owned=false;
            if(ch.speaker.error==0) ch.speaker.error=-5;
            ch.speaker.lastCode=ch.speaker.error;
        } else if(ch.speakerWantDisable &&
                  ch.speakerCommand==SpeakerCommand::None &&
                  !slot.inFlight.load(std::memory_order_acquire)) {
            ch.speakerWantDisable=false;
            ch.speakerCommand=SpeakerCommand::Off;
            if(!ch.speakerFailedFlag) ch.speaker.step=SpeakerStep::OffRequested;
            int rc=issueSpeakerCommand(index,wpadChan(index),WPAD_SPEAKER_CMD_OFF);
            if(rc<0) {
                ch.speakerCommand=SpeakerCommand::None;
                ch.speaker.phase=SpeakerPhase::Failed;
                ch.speaker.owned=false;
                ch.speaker.error=rc;
                ch.speaker.lastCode=rc;
            }
        }
    }
    if(ch.speaker.phase==SpeakerPhase::Playing) {
        if(!ch.extKnown || ch.extensionType==WPAD_EXT_DEV_NOT_FOUND ||
           ch.connection!=ch.speakerConnection) {
            ch.speaker.phase=SpeakerPhase::Failed;
            ch.speaker.owned=false;
            ch.speaker.error=-6;
            ch.speaker.lastCode=-6;
            clearStream(index);
        } else if(reached(now,ch.speakerDeadline)) {
            ch.speaker.error=reached(now,ch.speakerOverallDeadline)?-4:-7;
            ch.speaker.lastCode=ch.speaker.error;
            startSpeakerDisable(index,now,false,true);
        } else if(ch.streamComplete) {
            if(reached(now,ch.offAfterMs)) {
                startSpeakerDisable(index,now,false,false);
            }
        } else {
            bool finished=false, failed=false;
            streamSpeaker(index,now,finished,failed);
            if(failed) {
                if(ch.speaker.lastCode!=0) ch.speaker.error=ch.speaker.lastCode;
                else {
                    if(ch.speaker.error==0) ch.speaker.error=-8;
                    ch.speaker.lastCode=ch.speaker.error;
                }
                startSpeakerDisable(index,now,false,true);
            } else if(finished) {
                ch.streamComplete=true;
                ch.speaker.step=SpeakerStep::LastPacketWait;
            }
        }
    }
}

void Hardware::Impl::restoreSensorModes(int index, bool allowSdk) {
    auto& ch=channels[index];
    if(allowSdk && ch.extKnown && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
        if(ch.mpls.changed) restoreMode(index,ch.mpls);
        if(ch.ir.changed) KPADDisableDPD(kpadChan(index));
    }
    ch.mpls=SensorTestStatus{};
    ch.mplsConnection=0;
    ch.ir=SensorTestStatus{};
    ch.irConnection=0;
    ch.pad.mplusValid=false;
    ch.pad.mplusVel=Vec3f{};
    ch.pad.mplusAngles=Vec3f{};
    ch.pad.mplusDirection=Mat3f{};
    ch.pad.pointerValid=false;
    ch.pad.pointer=Vec2f{};
}

void Hardware::Impl::stopVibrationForChannel(int index) {
    if(vibration.active && vibration.source==index+1) {
        WPADControlMotor(wpadChan(index),FALSE);
        vibration.active=false;
        vibration.source=-1;
        vibration.deadlineMs=0;
    }
}

void Hardware::Impl::clearChannelMeasurements(int index) {
    channels[index].pad=PadMeasurements{};
}

void Hardware::Impl::resetChannelLoss(int index, bool restore) {
    auto& ch=channels[index];
    restoreSensorModes(index,restore);
    abandonSpeakerForSuspend(index,nowMs,restore);
    stopVibrationForChannel(index);
    ch.connection++;
    ch.extKnown=false;
    ch.extensionType=0;
    ch.pad=PadMeasurements{};
    ch.battery=BatteryStatus{};
    ch.mplsConnection=0;
    ch.irConnection=0;
    ch.desiredSensor=SensorKind::None;
    ch.desiredConnection=0;
    ch.activeSensor=SensorKind::None;
    ch.sensorBlocked=false;
    ch.restore=Impl::Channel::RestoreWait{};
    ch.settleUntil=0;
    ch.held=false;
    updateCapabilities(index);
}

void Hardware::Impl::invalidateChannel(int index, bool restore) {
    resetChannelLoss(index,restore);
}

Hardware::Hardware() : impl_(new Impl()) {}
Hardware::~Hardware()=default;

bool Hardware::init() {
    if(!impl_) return false;
    if(impl_->initialized) return true;
    for(int i=0;i<4;i++) {
        impl_->channels[i]=Impl::Channel{};
    }
    impl_->gamepad=GamePadMeasurements{};
    impl_->gamepadBattery=BatteryStatus{};
    impl_->vibration=Impl::VibrationState{};
    impl_->gcVibration=Impl::GcVibrationState{};
    impl_->nowMs=0;

    impl_->mplsWorkOk=false;
    uint32_t workSize=static_cast<uint32_t>(KPADGetMplsWorkSize());
    if(workSize>0) {
        if(g_mplsWorkSize<workSize) {
            constexpr std::size_t alignment=64;
            uint8_t* raw=new (std::nothrow) uint8_t[workSize+alignment];
            if(raw) {
                uintptr_t address=reinterpret_cast<uintptr_t>(raw);
                uintptr_t aligned=(address+alignment-1)&~static_cast<uintptr_t>(alignment-1);
                // Both the raw allocation and the aligned pointer are kept
                // for the process lifetime (nothing is freed by shutdown).
                g_mplsWorkBase=raw;
                g_mplsWork=reinterpret_cast<uint8_t*>(aligned);
                g_mplsWorkSize=workSize;
            }
        }
        if(g_mplsWork && g_mplsWorkSize>=workSize) {
            KPADSetMplsWorkarea(g_mplsWork);
            impl_->mplsWorkOk=true;
        }
    }

    gcStart();
    impl_->hidStarted=g_gc.registered.load();
    impl_->initialized=true;
    for(int i=0;i<4;i++) impl_->updateCapabilities(i);
    return true;
}

void Hardware::shutdown() {
    if(!impl_) return;
    if(impl_->vibration.active) {
        int source=impl_->vibration.source;
        if(source==0) VPADStopMotor(VPAD_CHAN_0);
        else if(source>=1 && source<=4) WPADControlMotor(wpadChan(source-1),FALSE);
        impl_->vibration=Impl::VibrationState{};
    }
    for(int i=0;i<4;i++) {
        impl_->abandonSpeakerForSuspend(i,impl_->nowMs,true);
        impl_->restoreSensorModes(i,true);
        impl_->stopVibrationForChannel(i);
        auto& ch=impl_->channels[i];
        ch.connection++;
        ch.extKnown=false;
        ch.extensionType=0;
        ch.pad=PadMeasurements{};
        ch.battery=BatteryStatus{};
        ch.mplsConnection=0;
        ch.irConnection=0;
        ch.desiredSensor=SensorKind::None;
        ch.desiredConnection=0;
        ch.activeSensor=SensorKind::None;
        ch.sensorBlocked=false;
        ch.restore=Impl::Channel::RestoreWait{};
        ch.settleUntil=0;
        ch.held=false;
        impl_->updateCapabilities(i);
    }
    impl_->gamepad=GamePadMeasurements{};
    impl_->gamepadBattery=BatteryStatus{};
    impl_->gcVibration=Impl::GcVibrationState{};
    if(impl_->hidStarted) {
        gcStop();
        impl_->hidStarted=false;
    }
    // g_mplsWork and its allocation are deliberately kept after shutdown,
    // until KPADShutdown() and process exit.
    impl_->initialized=false;
}

bool Hardware::initialized() const {
    return impl_ && impl_->initialized;
}
bool Hardware::motionPlusWorkareaReady() const {
    return impl_ && impl_->initialized && impl_->mplsWorkOk;
}

void Hardware::suspend() {
    if(!impl_) return;
    if(impl_->vibration.active) {
        int source=impl_->vibration.source;
        if(source==0) VPADStopMotor(VPAD_CHAN_0);
        else if(source>=1 && source<=4) WPADControlMotor(wpadChan(source-1),FALSE);
        impl_->vibration=Impl::VibrationState{};
    }
    for(int i=0;i<4;i++) {
        impl_->abandonSpeakerForSuspend(i,impl_->nowMs,true);
        impl_->restoreSensorModes(i,true);
        impl_->stopVibrationForChannel(i);
        auto& ch=impl_->channels[i];
        ch.connection++;
        ch.extKnown=false;
        ch.extensionType=0;
        ch.pad=PadMeasurements{};
        ch.battery=BatteryStatus{};
        ch.mplsConnection=0;
        ch.irConnection=0;
        ch.desiredSensor=SensorKind::None;
        ch.desiredConnection=0;
        ch.activeSensor=SensorKind::None;
        ch.sensorBlocked=false;
        ch.restore=Impl::Channel::RestoreWait{};
        ch.settleUntil=0;
        ch.held=false;
        impl_->updateCapabilities(i);
    }
    impl_->gamepad=GamePadMeasurements{};
    impl_->gamepadBattery=BatteryStatus{};
    impl_->gcVibration=Impl::GcVibrationState{};
    gcSuspend();
}

void Hardware::resume(uint64_t nowMs) {
    if(!impl_) return;
    impl_->nowMs=nowMs;
    g_gc.nextRetryMs.store(0,std::memory_order_release);
}

void Hardware::tick(uint64_t nowMs) {
    if(!impl_) return;
    impl_->nowMs=nowMs;
    if(impl_->gamepad.valid && expired(nowMs,impl_->gamepad.timestampMs,kMeasureExpiryMs)) {
        impl_->gamepad=GamePadMeasurements{};
        impl_->gamepadBattery=BatteryStatus{};
        if(impl_->vibration.active && impl_->vibration.source==0) {
            VPADStopMotor(VPAD_CHAN_0);
            impl_->vibration=Impl::VibrationState{};
        }
    }
    for(int i=0;i<4;i++) {
        auto& ch=impl_->channels[i];
        if(ch.pad.valid && expired(nowMs,ch.pad.timestampMs,kMeasureExpiryMs) && !ch.held) {
            impl_->invalidateChannel(i,true);
        }
        if(ch.mpls.phase==SensorPhase::Requested && reached(nowMs,ch.mpls.deadlineMs)) {
            ch.mpls.observedMode=rawActiveMode(i);
            ch.mpls.phase=SensorPhase::Failed;
            if(ch.mpls.changed && ch.extKnown &&
               ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
                if(ch.activeSensor==SensorKind::MotionPlus) {
                    const auto failed=ch.mpls;
                    ch.desiredSensor=SensorKind::None;
                    stopArbiterSensor(i+1,nowMs);
                    ch.mpls=failed; // Keep diagnostics while restoration finishes.
                } else restoreMode(i,ch.mpls);
            }
            ch.mpls.changed=false;
            ch.pad.mplusValid=false;
            ch.pad.mplusVel=Vec3f{};
            ch.pad.mplusAngles=Vec3f{};
            ch.pad.mplusDirection=Mat3f{};
        }
        if(ch.ir.phase==SensorPhase::Requested && ch.extKnown &&
           ch.irConnection==ch.connection && dpdEnabledIndex(i)) {
            ch.ir.phase=SensorPhase::Confirmed;
        }
        if(ch.ir.phase==SensorPhase::Requested && reached(nowMs,ch.ir.deadlineMs)) {
            ch.ir.phase=SensorPhase::Failed;
            if(ch.ir.changed && ch.extKnown &&
               ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
                if(ch.activeSensor==SensorKind::Infrared) {
                    const auto failed=ch.ir;
                    ch.desiredSensor=SensorKind::None;
                    stopArbiterSensor(i+1,nowMs);
                    ch.ir=failed;
                } else KPADDisableDPD(kpadChan(i));
            }
            ch.ir.changed=false;
            ch.pad.pointerValid=false;
            ch.pad.pointer=Vec2f{};
        }
        impl_->tickSpeaker(i,nowMs);
        pollRestore(i+1,nowMs);
    }
    if(impl_->vibration.active && reached(nowMs,impl_->vibration.deadlineMs)) {
        int source=impl_->vibration.source;
        if(source==0) VPADStopMotor(VPAD_CHAN_0);
        else if(source>=1 && source<=4) WPADControlMotor(wpadChan(source-1),FALSE);
        impl_->vibration=Impl::VibrationState{};
    }
    if(impl_->gcVibration.active && (reached(nowMs,impl_->gcVibration.deadlineMs) ||
       !g_gc.attached.load(std::memory_order_acquire))) {
        impl_->gcVibration=Impl::GcVibrationState{};
        gcRequestRumble(0);
    }
    gcPoll(nowMs);
}

void Hardware::captureGamePad(const VPADStatus& status, uint64_t nowMs) {
    if(!impl_) return;
    impl_->nowMs=nowMs;
    auto& g=impl_->gamepad;
    g.valid=true;
    g.timestampMs=nowMs;
    g.acc=readVec3(status.accelerometer.acc);
    g.gyro=readVec3(status.gyro);
    g.angle=readVec3(status.angle);
    g.direction=readMatrix(status.direction);
    auto& battery=impl_->gamepadBattery;
    battery.connected=true;
    battery.levelValid=status.battery!=0xff;
    battery.level=status.battery;
}

void Hardware::captureKPad(int source, const KPADStatus& status, uint64_t nowMs) {
    if(!impl_) return;
    if(source<1 || source>4) return;
    impl_->nowMs=nowMs;
    int index=source-1;
    auto& ch=impl_->channels[index];
    int ext=static_cast<int>(status.extensionType);
    if(ext==WPAD_EXT_DEV_NOT_FOUND) {
        bool anything=ch.extKnown || ch.pad.valid || ch.battery.connected ||
                      ch.mpls.phase!=SensorPhase::Idle ||
                      ch.ir.phase!=SensorPhase::Idle ||
                      ch.restore.active || ch.desiredSensor!=SensorKind::None ||
                      ch.activeSensor!=SensorKind::None || ch.sensorBlocked ||
                      ch.speaker.phase!=SpeakerPhase::Idle ||
                      (impl_->vibration.active && impl_->vibration.source==source);
        if(anything) impl_->invalidateChannel(index,false);
        return;
    }
    bool extChanged=ch.extKnown && ch.extensionType!=ext;
    if(extChanged) {
        bool expectedMpls=isMplsFamilyTransition(ch.extensionType,ext);
        if(!expectedMpls) {
            // Real accessory change: interrupts outputs, restores and cancels
            // both sensor requests. An SDK MotionPlus mode transition is not
            // an accessory change and preserves them.
            stopSpeaker(source);
            impl_->stopVibrationForChannel(index);
            if(ch.mpls.changed && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
                restoreMode(index,ch.mpls);
            }
            ch.mpls=SensorTestStatus{};
            ch.mplsConnection=0;
            if(ch.ir.changed && ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
                KPADDisableDPD(kpadChan(index));
            }
            ch.ir=SensorTestStatus{};
            ch.irConnection=0;
            ch.desiredSensor=SensorKind::None;
            ch.desiredConnection=0;
            ch.activeSensor=SensorKind::None;
            ch.sensorBlocked=false;
            ch.restore=Impl::Channel::RestoreWait{};
        }
        ch.pad=PadMeasurements{};
        ch.extensionType=ext;
        ch.extKnown=true;
        impl_->updateCapabilities(index);
    } else if(!ch.extKnown) {
        ch.pad=PadMeasurements{};
        ch.extensionType=ext;
        ch.extKnown=true;
        impl_->updateCapabilities(index);
    }

    PadMeasurements measurement;
    measurement.valid=true;
    measurement.timestampMs=nowMs;
    measurement.extensionType=ext;
    measurement.extensionKnown=true;
    if(isWiimoteExtension(ext)) {
        measurement.integrated=WPADIsMplsIntegrated(wpadChan(index));
    }
    measurement.acc=readVec3(status.acc);
    if(isNunchukExtension(ext)) {
        measurement.nunchukAccValid=true;
        measurement.nunchukAcc=readVec3(status.nunchuk.acc);
    }

    if(ch.mpls.phase==SensorPhase::Requested || ch.mpls.phase==SensorPhase::Confirmed) {
        ch.mpls.observedMode=rawActiveMode(index);
    }
    bool mplsNow=impl_->mplsWorkOk && ch.mpls.mode!=MotionPlusMode::None &&
                modeFromRaw(ch.mpls.observedMode)==ch.mpls.mode;
    if(ch.mpls.phase==SensorPhase::Requested &&
       ch.mplsConnection==ch.connection && mplsNow &&
       matchesMplsMode(ch.mpls.mode,ext)) {
        ch.mpls.phase=SensorPhase::Confirmed;
        ch.settleUntil=nowMs+kSettleMs;
    }
    if(ch.ir.phase==SensorPhase::Requested &&
       ch.irConnection==ch.connection && dpdEnabledIndex(index)) {
        ch.ir.phase=SensorPhase::Confirmed;
    }
    bool mplusValid=impl_->mplsWorkOk && isMplsExtension(ext) && mplsNow &&
                    ch.mpls.phase==SensorPhase::Confirmed &&
                    ch.mplsConnection==ch.connection;
    if(mplusValid) {
        measurement.mplusValid=true;
        measurement.mplusVel=readVec3(status.mplus.vel);
        measurement.mplusAngles=readVec3(status.mplus.angles);
        measurement.mplusDirection=readMatrix(status.mplus.dir);
    }
    measurement.pointerValid=(status.posValid>0 && ch.ir.phase==SensorPhase::Confirmed);
    if(measurement.pointerValid) measurement.pointer=readVec2(status.pos);
    ch.pad=measurement;
    ch.held=false;

    BatteryStatus battery;
    battery.connected=true;
    uint8_t level=static_cast<uint8_t>(WPADGetBatteryLevel(wpadChan(index)));
    battery.level=level;
    battery.levelValid=level<=4;
    if(ext==WPAD_EXT_PRO_CONTROLLER) {
        battery.wired=status.pro.wired!=0;
        battery.chargingKnown=true;
        battery.charging=(status.pro.charging!=0);
    }
    ch.battery=battery;
}

void Hardware::invalidateSource(int source) {
    if(!impl_) return;
    if(source==0) {
        if(impl_->vibration.active && impl_->vibration.source==0) {
            VPADStopMotor(VPAD_CHAN_0);
            impl_->vibration=Impl::VibrationState{};
        }
        impl_->gamepad=GamePadMeasurements{};
        impl_->gamepadBattery=BatteryStatus{};
    } else if(source>=1 && source<=4) {
        impl_->invalidateChannel(source-1,true);
    }
}

GamePadMeasurements Hardware::gamePad() const {
    return impl_ ? impl_->gamepad : GamePadMeasurements{};
}
PadMeasurements Hardware::pad(int source) const {
    if(!impl_ || source<1 || source>4) return PadMeasurements{};
    return impl_->channels[source-1].pad;
}
BatteryStatus Hardware::battery(int source) const {
    if(!impl_) return BatteryStatus{};
    if(source==0) return impl_->gamepadBattery;
    if(source>=1 && source<=4) return impl_->channels[source-1].battery;
    return BatteryStatus{};
}

bool Hardware::startMotionPlus(int source, uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(source<1 || source>4) return false;
    impl_->nowMs=nowMs;
    int index=source-1;
    auto& ch=impl_->channels[index];
    if(ch.restore.active) return false;
    if(ch.sensorBlocked) {
        ch.mpls=SensorTestStatus{};
        ch.mpls.phase=SensorPhase::Failed;
        ch.mpls.supported=false;
        ch.mpls.startedMs=nowMs;
        return false;
    }
    auto failUnsupported=[&] {
        ch.mpls=SensorTestStatus{};
        ch.mpls.phase=SensorPhase::Failed;
        ch.mpls.supported=false;
        ch.mpls.startedMs=nowMs;
        ch.mplsConnection=0;
        ch.pad.mplusValid=false;
        ch.pad.mplusVel=Vec3f{};
        ch.pad.mplusAngles=Vec3f{};
        ch.pad.mplusDirection=Mat3f{};
        return false;
    };
    if(!impl_->mplsWorkOk || !ch.extKnown ||
       ch.extensionType==WPAD_EXT_DEV_NOT_FOUND) return failUnsupported();
    MotionPlusMode mode=modeForExtension(ch.extensionType);
    if(mode==MotionPlusMode::None) return failUnsupported();
    if(ch.mpls.phase==SensorPhase::Requested ||
       ch.mpls.phase==SensorPhase::Confirmed) return true;
    int previousRaw=rawActiveMode(index);
    auto previous=modeFromRaw(previousRaw);
    SensorTestStatus status;
    status.phase=SensorPhase::Requested;
    status.supported=true;
    status.previous=previous;
    status.initiallyEnabled=previous!=MotionPlusMode::None;
    status.changed=previous!=mode;
    status.mode=mode;
    status.requestedMode=rawMode(mode);
    status.observedMode=previousRaw;
    status.startedMs=nowMs;
    status.deadlineMs=nowMs+kConfirmMs;
    ch.mpls=status;
    ch.mplsConnection=ch.connection;
    ch.pad.mplusValid=false;
    ch.pad.mplusVel=Vec3f{};
    ch.pad.mplusAngles=Vec3f{};
    ch.pad.mplusDirection=Mat3f{};
    if(status.changed) enableMpls(kpadChan(index),mode);
    return true;
}

void Hardware::stopMotionPlus(int source) {
    if(!impl_ || source<1 || source>4) return;
    int index=source-1;
    auto& ch=impl_->channels[index];
    if(ch.mpls.changed && ch.extKnown &&
       ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
        restoreMode(index,ch.mpls);
    }
    SensorTestStatus status;
    status.supported=impl_->mplsWorkOk && ch.extKnown &&
        ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND &&
        modeForExtension(ch.extensionType)!=MotionPlusMode::None;
    ch.mpls=status;
    ch.mplsConnection=0;
    ch.pad.mplusValid=false;
    ch.pad.mplusVel=Vec3f{};
    ch.pad.mplusAngles=Vec3f{};
    ch.pad.mplusDirection=Mat3f{};
}

SensorTestStatus Hardware::motionPlus(int source) const {
    if(!impl_ || source<1 || source>4) return SensorTestStatus{};
    return impl_->channels[source-1].mpls;
}

bool Hardware::startInfrared(int source, uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(source<1 || source>4) return false;
    impl_->nowMs=nowMs;
    int index=source-1;
    auto& ch=impl_->channels[index];
    if(ch.restore.active) return false;
    if(ch.sensorBlocked) {
        ch.ir=SensorTestStatus{};
        ch.ir.phase=SensorPhase::Failed;
        ch.ir.supported=false;
        ch.ir.startedMs=nowMs;
        return false;
    }
    if(!ch.extKnown || !isWiimoteExtension(ch.extensionType)) {
        ch.ir=SensorTestStatus{};
        ch.ir.phase=SensorPhase::Failed;
        ch.ir.supported=false;
        ch.ir.startedMs=nowMs;
        ch.irConnection=0;
        ch.pad.pointerValid=false;
        ch.pad.pointer=Vec2f{};
        return false;
    }
    if(ch.ir.phase==SensorPhase::Requested ||
       ch.ir.phase==SensorPhase::Confirmed) return true;
    bool enabled=dpdEnabledIndex(index);
    SensorTestStatus status;
    status.supported=true;
    status.initiallyEnabled=enabled;
    status.changed=!enabled;
    status.startedMs=nowMs;
    if(enabled) {
        status.phase=SensorPhase::Confirmed;
        status.deadlineMs=0;
    } else {
        status.phase=SensorPhase::Requested;
        status.deadlineMs=nowMs+kConfirmMs;
    }
    ch.ir=status;
    ch.irConnection=ch.connection;
    ch.pad.pointerValid=false;
    ch.pad.pointer=Vec2f{};
    if(!enabled) KPADEnableDPD(kpadChan(index));
    return true;
}

void Hardware::stopInfrared(int source) {
    if(!impl_ || source<1 || source>4) return;
    int index=source-1;
    auto& ch=impl_->channels[index];
    if(ch.ir.changed && ch.extKnown &&
       ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND) {
        KPADDisableDPD(kpadChan(index));
    }
    SensorTestStatus status;
    status.supported=ch.extKnown && isWiimoteExtension(ch.extensionType);
    ch.ir=status;
    ch.irConnection=0;
    ch.pad.pointerValid=false;
    ch.pad.pointer=Vec2f{};
}

SensorTestStatus Hardware::infrared(int source) const {
    if(!impl_ || source<1 || source>4) return SensorTestStatus{};
    return impl_->channels[source-1].ir;
}
bool Hardware::dpdEnabled(int source) const {
    if(!impl_ || !impl_->initialized || source<1 || source>4) return false;
    return dpdEnabledIndex(source-1);
}

void Hardware::stopArbiterSensor(int source,uint64_t nowMs) {
    if(!impl_) return;
    const int index=source-1;
    auto& ch=impl_->channels[index];
    const SensorKind from=ch.activeSensor;
    if(from==SensorKind::None) return;
    ch.activeSensor=SensorKind::None;
    auto& w=ch.restore;
    w={};
    // A cancelled enable can still arrive after the disable. The initial
    // SDK value alone is not proof of restoration until the request expires.
    const auto& request=from==SensorKind::MotionPlus ? ch.mpls : ch.ir;
    if(request.phase==SensorPhase::Requested) w.pendingUntil=request.deadlineMs;
    w.connection=ch.connection;
    w.startedMs=nowMs;
    w.deadlineMs=nowMs+kConfirmMs;
    if(from==SensorKind::MotionPlus) {
        w.mplsPrevious=ch.mpls.previous;
        w.mplsWait=ch.mpls.changed && ch.extKnown &&
            ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND;
        stopMotionPlus(source);
    } else if(from==SensorKind::Infrared) {
        w.irWait=ch.ir.changed && ch.extKnown &&
            ch.extensionType!=WPAD_EXT_DEV_NOT_FOUND;
        stopInfrared(source);
    }
    if(w.mplsWait || w.irWait) w.active=true;
    else w={};
}

void Hardware::startArbiterSensor(int source,SensorKind kind,uint64_t nowMs) {
    if(!impl_) return;
    const int index=source-1;
    auto& ch=impl_->channels[index];
    if(kind==SensorKind::None) {
        ch.activeSensor=SensorKind::None;
        return;
    }
    bool started=false;
    if(kind==SensorKind::Infrared) started=startInfrared(source,nowMs);
    else if(kind==SensorKind::MotionPlus) started=startMotionPlus(source,nowMs);
    if(started) ch.activeSensor=kind;
    else if(ch.activeSensor==kind) ch.activeSensor=SensorKind::None;
}

void Hardware::pollRestore(int source,uint64_t nowMs) {
    if(!impl_) return;
    const int index=source-1;
    auto& ch=impl_->channels[index];
    auto& w=ch.restore;
    if(!w.active) return;
    if(nowMs==w.startedMs) return;
    if(w.connection!=ch.connection) {
        w={};
        return;
    }
    bool caught=false;
    if(w.mplsWait) {
        caught=rawActiveMode(index)==rawMode(w.mplsPrevious) &&
            (w.mplsPrevious!=MotionPlusMode::None || !isMplsExtension(ch.extensionType));
    } else if(w.irWait) {
        caught=!dpdEnabledIndex(index);
    }
    if(!caught) w.pendingUntil=0; // Saw the late activation.
    if(caught && w.pendingUntil && !reached(nowMs,w.pendingUntil)) return;
    if(caught) {
        if(w.mplsWait) ch.settleUntil=nowMs+kSettleMs;
        w={};
        if(ch.desiredSensor!=SensorKind::None && !ch.sensorBlocked &&
           ch.desiredConnection==ch.connection) {
            startArbiterSensor(source,ch.desiredSensor,nowMs);
        }
        return;
    }
    if(reached(nowMs,w.deadlineMs)) {
        const SensorKind target=ch.desiredSensor;
        w={};
        ch.desiredSensor=SensorKind::None;
        ch.desiredConnection=0;
        ch.sensorBlocked=true;
        if(target==SensorKind::Infrared) {
            ch.ir=SensorTestStatus{};
            ch.ir.phase=SensorPhase::Failed;
            ch.ir.supported=false;
            ch.ir.startedMs=nowMs;
            ch.pad.pointerValid=false;
            ch.pad.pointer=Vec2f{};
        } else if(target==SensorKind::MotionPlus) {
            ch.mpls=SensorTestStatus{};
            ch.mpls.phase=SensorPhase::Failed;
            ch.mpls.supported=false;
            ch.mpls.startedMs=nowMs;
            ch.pad.mplusValid=false;
            ch.pad.mplusVel=Vec3f{};
            ch.pad.mplusAngles=Vec3f{};
            ch.pad.mplusDirection=Mat3f{};
        }
    }
}

bool Hardware::selectSensor(int source,SensorKind kind,uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(source<1 || source>4) return false;
    impl_->nowMs=nowMs;
    const int index=source-1;
    auto& ch=impl_->channels[index];
    if(kind==SensorKind::None) {
        if(ch.mpls.phase==SensorPhase::Failed) ch.mpls={};
        if(ch.ir.phase==SensorPhase::Failed) ch.ir={};
    }
    if(ch.sensorBlocked) {
        ch.desiredSensor=SensorKind::None;
        if(kind==SensorKind::None) return true;
        if(kind==SensorKind::Infrared) {
            ch.ir=SensorTestStatus{};
            ch.ir.phase=SensorPhase::Failed;
            ch.ir.supported=false;
            ch.ir.startedMs=nowMs;
        } else {
            ch.mpls=SensorTestStatus{};
            ch.mpls.phase=SensorPhase::Failed;
            ch.mpls.supported=false;
            ch.mpls.startedMs=nowMs;
        }
        return false;
    }
    ch.desiredSensor=kind;
    ch.desiredConnection=ch.connection;
    pollRestore(source,nowMs);
    if(ch.restore.active) return true;
    if(ch.sensorBlocked) return kind==SensorKind::None;
    if(kind==SensorKind::None) {
        if(ch.activeSensor!=SensorKind::None) stopArbiterSensor(source,nowMs);
        return true;
    }
    if(ch.activeSensor==kind) {
        const bool failed=kind==SensorKind::MotionPlus?
            ch.mpls.phase==SensorPhase::Failed:
            kind==SensorKind::Infrared?ch.ir.phase==SensorPhase::Failed:false;
        if(!failed) return true;
        // Voluntary retry after an explicit failure: start the sensor again.
        ch.activeSensor=SensorKind::None;
    }
    if(ch.activeSensor!=SensorKind::None) {
        stopArbiterSensor(source,nowMs);
        if(ch.restore.active) return true;
    }
    startArbiterSensor(source,kind,nowMs);
    return true;
}

SensorKind Hardware::selectedSensor(int source) const {
    if(!impl_ || source<1 || source>4) return SensorKind::None;
    return impl_->channels[source-1].desiredSensor;
}
bool Hardware::sensorRestoring(int source) const {
    if(!impl_ || source<1 || source>4) return false;
    return impl_->channels[source-1].restore.active;
}
bool Hardware::motionPlusSwitching(int source) const {
    if(!impl_ || source<1 || source>4) return false;
    const auto& ch=impl_->channels[source-1];
    return ch.held || (ch.restore.active && ch.restore.mplsWait) ||
        ch.mpls.phase==SensorPhase::Requested || !reached(impl_->nowMs,ch.settleUntil);
}
Read Hardware::holdReading(int source,uint64_t nowMs) {
    if(!impl_ || source<1 || source>4) return Read::Good;
    auto& ch=impl_->channels[source-1];
    if(!ch.pad.valid || !motionPlusSwitching(source)) return Read::Good;
    ch.held=!reached(nowMs,ch.pad.timestampMs+kHoldMs);
    return ch.held?Read::Hold:Read::Lost;
}
bool Hardware::sensorUnavailable(int source) const {
    if(!impl_ || source<1 || source>4) return false;
    return impl_->channels[source-1].sensorBlocked;
}

bool Hardware::startVibration(int source, uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(source<0 || source>4) return false;
    impl_->nowMs=nowMs;
    if(source>=1) {
        auto& ch=impl_->channels[source-1];
        if(!ch.extKnown || ch.extensionType==WPAD_EXT_DEV_NOT_FOUND ||
           (ch.held && expired(nowMs,ch.pad.timestampMs,kMeasureExpiryMs))) return false;
    }
    auto& vibration=impl_->vibration;
    if(vibration.active) {
        if(vibration.source==source) return false;
        if(vibration.source==0) VPADStopMotor(VPAD_CHAN_0);
        else if(vibration.source>=1 && vibration.source<=4) {
            WPADControlMotor(wpadChan(vibration.source-1),FALSE);
        }
        vibration=Impl::VibrationState{};
    }
    if(source==0) {
        if(!impl_->gamepad.valid || VPADControlMotor(VPAD_CHAN_0,kGamePadMotorPattern,kGamePadMotorBits)<0) return false;
    } else {
        if(!WPADIsMotorEnabled()) return false;
        WPADControlMotor(wpadChan(source-1),TRUE);
    }
    vibration.active=true;
    vibration.source=source;
    vibration.deadlineMs=nowMs+kPulseMs;
    return true;
}

void Hardware::stopVibration(int source) {
    if(!impl_ || !impl_->vibration.active) return;
    if(impl_->vibration.source!=source) return;
    if(source==0) VPADStopMotor(VPAD_CHAN_0);
    else if(source>=1 && source<=4) WPADControlMotor(wpadChan(source-1),FALSE);
    impl_->vibration=Impl::VibrationState{};
}

void Hardware::stopAllVibration() {
    if(!impl_ || !impl_->vibration.active) return;
    stopVibration(impl_->vibration.source);
}

bool Hardware::vibrationActive(int source) const {
    return impl_ && impl_->vibration.active && impl_->vibration.source==source;
}

bool Hardware::wpadMotorEnabled(int source) const {
    if(!impl_ || !impl_->initialized || source<1 || source>4) return false;
    return WPADIsMotorEnabled()!=0;
}

bool Hardware::startSpeaker(int source, uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(source<1 || source>4) return false;
    impl_->nowMs=nowMs;
    int index=source-1;
    auto& ch=impl_->channels[index];
    // A running sound keeps its state, so that it is always switched off.
    if(ch.speaker.phase==SpeakerPhase::Starting ||
       ch.speaker.phase==SpeakerPhase::Playing ||
       ch.speaker.phase==SpeakerPhase::Stopping) return false;
    if(!ch.extKnown || ch.extensionType==WPAD_EXT_DEV_NOT_FOUND ||
       (ch.held && expired(nowMs,ch.pad.timestampMs,kMeasureExpiryMs))) {
        ch.speaker=SpeakerStatus{};
        ch.speaker.phase=SpeakerPhase::Failed;
        ch.speaker.startedMs=nowMs;
        ch.speaker.error=-1;
        ch.speaker.lastCode=-1;
        return false;
    }
    WPADChan chan=wpadChan(index);
    if(WPADIsSpeakerEnabled(chan)!=0) {
        ch.speaker=SpeakerStatus{};
        ch.speaker.phase=SpeakerPhase::Busy;
        ch.speaker.owned=false;
        ch.speaker.startedMs=nowMs;
        return false;
    }
    auto& slot=g_speakerSlots[index];
    if(slot.inFlight.load(std::memory_order_acquire)) {
        ch.speaker=SpeakerStatus{};
        ch.speaker.phase=SpeakerPhase::Failed;
        ch.speaker.startedMs=nowMs;
        ch.speaker.error=-2;
        ch.speaker.lastCode=-2;
        return false;
    }
    ch.speakerOrphanOn=false;
    ch.speakerOrphanConnection=0;
    impl_->clearStream(index);
    ch.speaker=SpeakerStatus{};
    ch.speaker.phase=SpeakerPhase::Starting;
    ch.speaker.step=SpeakerStep::OnRequested;
    ch.speaker.owned=false;
    ch.speaker.startedMs=nowMs;
    ch.speaker.error=0;
    ch.speaker.lastCode=0;
    ch.speaker.packetsSent=0;
    ch.speakerConnection=ch.connection;
    ch.speakerCommand=Impl::SpeakerCommand::On;
    ch.speakerExplicitStop=false;
    ch.speakerWantDisable=false;
    ch.speakerFailedFlag=false;
    ch.speakerFailureError=0;
    ch.speakerDeadline=nowMs+kSpeakerAbandonMs;
    ch.speakerOverallDeadline=ch.speakerDeadline;
    int rc=issueSpeakerCommand(index,chan,WPAD_SPEAKER_CMD_ON);
    ch.speaker.lastCode=rc<0?rc:0;
    if(rc<0) {
        ch.speakerCommand=Impl::SpeakerCommand::None;
        ch.speaker.phase=SpeakerPhase::Failed;
        ch.speaker.error=rc;
        ch.speaker.lastCode=rc;
        return false;
    }
    return true;
}

void Hardware::stopSpeaker(int source) {
    if(!impl_ || source<1 || source>4) return;
    int index=source-1;
    auto& ch=impl_->channels[index];
    uint64_t now=impl_->nowMs;
    if(ch.speaker.phase==SpeakerPhase::Busy ||
       ch.speaker.phase==SpeakerPhase::Done ||
       ch.speaker.phase==SpeakerPhase::Failed ||
       ch.speaker.phase==SpeakerPhase::Idle) {
        // Keep step, last code and counters until the next attempt or a
        // connection change so the result stays visible after stopping.
        if(ch.speaker.phase==SpeakerPhase::Idle && !ch.speaker.owned)
            impl_->clearStream(index);
        return;
    }
    if(ch.speaker.phase==SpeakerPhase::Starting) {
        // Wait for the pending callback (bounded by its 5 s deadline); when
        // ON succeeds, the callback path directly requests OFF instead of PLAY.
        ch.speakerExplicitStop=true;
        return;
    }
    if(ch.speaker.phase==SpeakerPhase::Stopping) {
        // A natural stop keeps Done; an explicit/failed stop already has its
        // flags. Do not alter the outcome or the retained diagnostics.
        return;
    }
    if(ch.speaker.phase==SpeakerPhase::Playing && ch.speaker.owned) {
        impl_->startSpeakerDisable(index,now,true,false);
        return;
    }
}

void Hardware::stopAllSpeakers() {
    for(int source=1;source<=4;source++) stopSpeaker(source);
}

SpeakerStatus Hardware::speaker(int source) const {
    if(!impl_ || source<1 || source>4) return SpeakerStatus{};
    return impl_->channels[source-1].speaker;
}

GameCubeSnapshot Hardware::gameCube() const {
    GameCubeSnapshot snapshot;
    auto& g=g_gc;
    snapshot.status=static_cast<GameCubeAdapterStatus>(
        g.status.load(std::memory_order_acquire));
    snapshot.error=g.lastError.load(std::memory_order_acquire);
    bool attached=g.attached.load(std::memory_order_acquire);
    bool registered=g.registered.load(std::memory_order_acquire);
    bool closing=g.closing.load(std::memory_order_acquire);
    snapshot.available=attached && registered && !closing &&
        snapshot.status==GameCubeAdapterStatus::Ready;
    {
        std::lock_guard<std::mutex> lock(g.reportMutex);
        snapshot.sequence=g.sequence;
        snapshot.hasReport=g.hasReport;
        std::memcpy(snapshot.report.data(),g.report,
                    static_cast<size_t>(kGcReportSize));
    }
    return snapshot;
}

bool Hardware::startGameCubeVibration(int port, uint64_t nowMs) {
    if(!impl_ || !impl_->initialized) return false;
    if(port<0 || port>=4) return false;
    auto& g=g_gc;
    if(!g.attached.load(std::memory_order_acquire) ||
       g.closing.load(std::memory_order_acquire)) return false;
    if(static_cast<GameCubeAdapterStatus>(g.status.load(std::memory_order_acquire))!=
       GameCubeAdapterStatus::Ready) return false;
    const auto snapshot=gameCube();
    const auto status=snapshot.report[1+9*port];
    if(!snapshot.hasReport || (status&0x34)!=0x14) return false;
    uint8_t bit=static_cast<uint8_t>(1u<<port);
    if(impl_->gcVibration.active && impl_->gcVibration.mask==bit) return false;
    impl_->gcVibration.active=true;
    impl_->gcVibration.mask=bit;
    impl_->gcVibration.deadlineMs=nowMs+kPulseMs;
    gcRequestRumble(bit);
    return true;
}

void Hardware::stopGameCubeVibration(int port) {
    if(!impl_ || port<0 || port>=4) return;
    if(impl_->gcVibration.active &&
       (impl_->gcVibration.mask & static_cast<uint8_t>(1u<<port))) {
        stopAllGameCubeVibration();
    }
}

void Hardware::stopAllGameCubeVibration() {
    if(!impl_) return;
    impl_->gcVibration=Impl::GcVibrationState{};
    gcRequestRumble(0);
}

uint8_t Hardware::gameCubeVibrationMask() const {
    if(!impl_ || !impl_->gcVibration.active) return 0;
    return impl_->gcVibration.mask;
}

} // namespace testpad
