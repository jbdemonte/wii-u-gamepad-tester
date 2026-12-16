#pragma once
#include "finish.hpp"
#include "session.hpp"
#include "hardware.hpp"
#include <padscore/kpad.h>
#include <vpad/input.h>

namespace testpad {
struct Readings {
    VPADStatus pad{};
    int count=0,error=0;
    KPADStatus channels[4]{};
    int counts[4]{},errors[4]{};
    GameCubeSnapshot adapter{};
    int probe=0;
};
struct App {
    Hardware hardware;
    Finish finish;
    unsigned measuredGeneration=0;
    int measured=-1;
    diag::Page effect=diag::Page::Live;
    uint64_t effectStart=0;
    int effectSource=-1;
    Monitor monitor;
    diag::Session session;
    diag::ConnectionController connection;
    bool connectionRestore=false;
    int connectionRestoreChannel=-1;
    bool monitorTouchBlocked=false;
    bool savedLocked=false;
    int savedSelected=-1;
    bool pendingRestore=false;
    using Ports=std::array<diag::GcPort,diag::gcPorts>;
    Ports currentPorts{};
    uint32_t lastGcSequence=0;
    bool haveGcSequence=false;
    uint64_t gcReportTime=0;
    diag::Action pulseAction{};
    bool pulseSuccess=false;
    void start(uint64_t now);
    void suspend(uint64_t now);
    void resume(uint64_t now);
    bool update(uint64_t now,const Readings&);
};
}
