#include "session.hpp"

namespace testpad::diag {
static_assert(pointerX0==pointerAreaX0 && pointerX1==pointerAreaX1 &&
              pointerY0==pointerAreaY0 && pointerY1==pointerAreaY1,
              "pointer field bounds must match the portable logic");
namespace {
constexpr int menuCells=menuRows*menuCols;
// Pages that run a sensor, an effect or a full screen output: leaving one
// stops it, and a disconnect stops it too.
bool activePage(Page page) {
    return page==Page::Lcd || page==Page::Touch || page==Page::Motion ||
           page==Page::Infrared || page==Page::Rumble || page==Page::Speaker ||
           page==Page::Connection;
}
bool inBox(int x,int y,int x0,int x1,int y0,int y1) {
    return x>=x0 && x<=x1 && y>=y0 && y<=y1;
}
const Page menuPages[menuCells]={Page::Buttons,Page::Sticks,Page::Motion,Page::Infrared,
    Page::LcdIntro,Page::Touch,Page::Rumble,Page::Speaker,Page::Ports,Page::Live};
bool menuHit(int x,int y,int& index) {
    for(int i=0;i<menuCells;i++) {
        const int x0=menuX+menuStepX*(i%menuCols), y0=menuY+menuStepY*(i/menuCols);
        if(inBox(x,y,x0,x0+menuW-1,y0,y0+menuH-1)) { index=i; return true; }
    }
    return false;
}
// A MotionPlus activation/deactivation changes the SDK extension code inside
// the same accessory family (Remote, Nunchuk or Classic). A real accessory
// change changes the family/kind and remains a source loss.
bool expectedModeTransition(Kind oldKind,int oldExt,Kind newKind,int newExt) {
    if(oldKind!=newKind) return false;
    if(oldKind!=Kind::Remote && oldKind!=Kind::Nunchuk && oldKind!=Kind::Classic)
        return false;
    if(oldExt<0 || newExt<0) return false;
    if(oldExt==newExt) return false;
    return family(oldExt)==oldKind && family(newExt)==oldKind;
}
}

bool wiimoteMenuFamily(Kind kind) {
    return kind==Kind::Remote || kind==Kind::Nunchuk || kind==Kind::Classic;
}

const MenuDestination& wiimoteMenuDestination(int index) {
    static const MenuDestination destinations[wiimoteMenuCells]={
        {Page::Buttons,false,MotionTab::Tilt,Word::MenuButtons},
        {Page::Sticks,false,MotionTab::Tilt,Word::MenuSticks},
        {Page::Motion,true,MotionTab::Tilt,Word::MenuTilt3D},
        {Page::Infrared,true,MotionTab::Point,Word::MenuIrPointer},
        {Page::Connection,false,MotionTab::Tilt,Word::MenuConnection},
        {Page::Motion,true,MotionTab::MotionPlus,Word::MenuGyroscope},
        {Page::Rumble,false,MotionTab::Tilt,Word::MenuRumble},
        {Page::Speaker,false,MotionTab::Tilt,Word::MenuSpeaker},
        {Page::Ports,false,MotionTab::Tilt,Word::MenuPorts},
        {Page::Live,false,MotionTab::Tilt,Word::MenuLive}
    };
    static const MenuDestination fallback{};
    if(index<0 || index>=wiimoteMenuCells) return fallback;
    return destinations[index];
}

int motionTabMenuCell(MotionTab tab) {
    for(int i=0;i<menuCells;++i) {
        const auto& dest=wiimoteMenuDestination(i);
        if(dest.hasTab && dest.tab==tab) return i;
    }
    return 2;
}

Page menuPage(int index, Kind kind) {
    if(index<0 || index>=menuCells) return Page::Live;
    if(wiimoteMenuFamily(kind)) return wiimoteMenuDestination(index).page;
    return menuPages[index];
}

bool Session::motionAvailable(Kind kind) {
    return kind==Kind::GamePad || kind==Kind::Remote ||
           kind==Kind::Nunchuk || kind==Kind::Classic;
}

bool Session::menuCellAvailable(int index,const Monitor& m) const {
    if(index<0 || index>=menuCells) return false;
    const Kind kind=source>=0 && source<5?m.pads[source].kind:Kind::Unknown;
    return available(menuPage(index,kind),m);
}

bool Session::available(Page target,const Monitor& m) const {
    if(target==Page::Live || target==Page::Ports || target==Page::Menu) return true;
    if(source<0 || source>=gcSource0+gcPorts) return false;
    if(source>=gcSource0) {
        const auto& g=ports[source-gcSource0];
        return g.present && (target==Page::Buttons || target==Page::Sticks ||
            (target==Page::Rumble && g.wired && g.motor && !g.wavebird));
    }
    const auto& pad=m.pads[source];
    if(!pad.supported()) return false;
    bool remote=pad.kind!=Kind::GamePad && pad.kind!=Kind::Pro;
    switch(target) {
    case Page::Buttons: case Page::Rumble: return true;
    case Page::Sticks: return pad.kind!=Kind::Remote;
    case Page::Motion: return motionAvailable(pad.kind);
    case Page::Infrared: case Page::Speaker: return remote;
    case Page::Connection: return remote;
    default: return pad.kind==Kind::GamePad;
    }
}

void Session::measure(const Monitor& monitor,int slot,uint64_t time) {
    const Sample& s=monitor.pads[slot];
    if(s.kind!=testpad::Kind::Remote) left.update(s.left,time);
    const bool two=s.kind==testpad::Kind::Classic || s.kind==testpad::Kind::Pro ||
                   s.kind==testpad::Kind::GamePad;
    if(two) right.update(s.right,time);
    if(s.kind==testpad::Kind::Classic) { l.update(s.l); r.update(s.r); }
}

void Session::gcMeasure(int port,uint64_t time) {
    const GcPort& g=ports[port-gcSource0];
    if(!g.valid) return; // No fresh decoding: nothing is measured.
    // The two sticks in raw values minus the nominal 128 mark, and the
    // triggers raw, without auto-centering.
    left.update({float(g.analog[0])-128.f,float(g.analog[1])-128.f},time);
    right.update({float(g.analog[2])-128.f,float(g.analog[3])-128.f},time);
    l.update(float(g.analog[4]));
    r.update(float(g.analog[5]));
}

void Session::feedGravity(const Monitor& monitor,const SensorFrame& sensors) {
    int index=page==Page::Live?monitor.selected:source;
    Kind k=index>=1 && index<=4?monitor.pads[index].kind:Kind::Offline;
    if(index!=displayed || k!=accessory || !wiimoteMenuFamily(k)) {
        remotePose={};
        nunPose={};
        displayed=index;
        accessory=k;
    }
    if(!wiimoteMenuFamily(k)) return;
    auto& p=sensors[index];
    remotePose.update(p.valid,gravityToFrame(p.acc),p.timestamp,now);
    if(k==Kind::Nunchuk) nunPose.update(p.nunchukAccValid,nunchukToFrame(p.nunchukAcc),p.timestamp,now);
}

void Session::reset() { *this=Session{}; }

Action Session::leaveConnection(const Monitor& m) {
    if(page!=Page::Connection) return Action::None;
    const bool sourceAvailable=source>=1 && source<=4 && m.pads[source].supported() && m.pads[source].kind!=Kind::Pro;
    page=sourceAvailable?Page::Menu:Page::Live;
    gcHolding=false;
    progress=0;
    for(auto& k:inputs) if(k.timing) k.blocked=true;
    if(touchHeld) touchArmed=false;
    buttons.reset();
    extra.reset();
    left.reset(); right.reset(); l.reset(); r.reset();
    resetMotionTests();
    if(page==Page::Live) {
        source=-1;
        menuOrigin=0;
    } else {
        const Kind kind=source>=1 && source<=4?m.pads[source].kind:Kind::Unknown;
        focus=wiimoteMenuFamily(kind)?4:0;
    }
    lcd.running=false;
    return Action::None;
}

void Session::restoreConnection(int channel) {
    *this=Session{};
    page=Page::Connection;
    source=channel;
    menuOrigin=4;
    touchHeld=true;
    touchArmed=false;
}

void Session::resetMotionTests() {
    tilt={};
    gyro={};
    pointer.reset();
    mplusRequested=false;
    details=false;
}

unsigned Session::availableMask(const Monitor& m) const {
    unsigned mask=0;
    for(int i=0;i<8;i++) if(menuCellAvailable(i,m) && (i!=5 || source==0 || confirmed[source])) mask|=1u<<i;
    return mask;
}
int Session::buttonCount() const {
    int count=0;
    for(unsigned i=1;i<=Z;i*=2) count+=(buttons.countOf(Button(i))>0)+(extra.countOf(Button(i))>0);
    return count;
}
int Session::expectedButtons(const Monitor& m) const {
    if(source>=5) return 12;
    auto k=m.pads[source].kind;
    return k==Kind::Nunchuk?12:k==Kind::Remote?10:k==Kind::Classic?24:16;
}
void Session::finishEffect(Page origin,int slot,bool accepted,bool normal) {
    if(accepted && normal && slot==source && page==origin && (origin==Page::Rumble || origin==Page::Speaker))
        done[slot]|=1u<<(origin==Page::Rumble?6:7);
}
Action Session::update(const Monitor& m,const Frame& frame,const std::array<GcPort,gcPorts>& current,
                       bool fresh,uint64_t time,const SensorFrame& sensors) {
    center=false;
    Action result=navigate(m,frame,current,fresh,time,sensors);
    // App restores the live selection after navigation, then feeds that source.
    if(page!=Page::Live) feedGravity(m,sensors);
    if(source<0 || page==Page::Live) return result;
    auto& history=done[source];
    if(page==Page::Buttons && buttonCount()==expectedButtons(m)) history|=1;
    if(page==Page::Sticks) {
        float x,y;
        if(left.restAverage(x,y) && (accessory==Kind::Nunchuk || right.restAverage(x,y))) history|=2;
    }
    if(page==Page::Summary) history|=1<<5;
    if(page==Page::Lcd && lcd.color==LcdColor::Gray) history|=1<<4;
    if(page==Page::Motion) {
        const auto& sensor=sensors[source];
        if(!source || motionTab==MotionTab::MotionPlus) {
            bool ready=!source || (sensor.mplsPhase==MotionSensorPhase::Confirmed &&
                !sensor.restoring && !sensor.blocked && result!=Action::StartMotion);
            if(source && ready) confirmed[source]=true;
            gyro.update(ready,sensor.directionValid && time-sensor.timestamp<250,sensor.direction,
                        source?&remotePose:nullptr,center);
            if(gyro.valid && gyro.distance>=30) history|=1<<(source?5:2);
        } else if(motionTab==MotionTab::Tilt) {
            tilt.update(remotePose,!details);
            if(tilt.complete()) history|=1<<2;
        } else if(pointer.complete()) history|=1<<3;
    }
    return result;
}

Action Session::navigate(const Monitor& m,const Frame& frame,
        const std::array<GcPort,gcPorts>& current,bool fresh,uint64_t time,
        const SensorFrame& sensors) {
    now=time;
    gcHolding=false;
    progress=0;
    unsigned press=0;
    std::array<unsigned,9> fronts{},allFronts{};
    int shortcut=-1;
    auto read=[&](int index,int slot,bool connected,bool sampled,unsigned bits,unsigned mask) {
        auto& key=inputs[index];
        if(!connected) { key={}; return; }
        if(!sampled) return;
        if(key.connected) {
            const unsigned edge=bits & ~key.held;
            press|=edge;
            if(index<5) fronts[slot]|=edge;
            allFronts[slot]|=edge;
        } else key.blocked=(bits&mask)!=0;
        key.connected=true;
        key.held=bits;
        if((bits&mask)!=mask) {
            key.timing=false;
            if(!(bits&mask)) key.blocked=false;
        } else if(!key.blocked) {
            if(!key.timing) { key.timing=true; key.start=time; }
            const auto elapsed=time-key.start;
            if(int(std::min(elapsed,shortcutMs))>progress) {
                progress=int(std::min(elapsed,shortcutMs));
                gcHolding=slot>=gcSource0;
            }
            if(elapsed>=shortcutMs) {
                if(page!=Page::Connection || (index<5 && (slot==0 || slot==source)))
                    shortcut=slot;
                key.blocked=true;
            }
        }
    };
    auto forget=[&](int slot) {
        done[slot]=0; confirmed[slot]=false; ++generation[slot];
    };
    bool lost=false;
    for(int i=0;i<5;i++) {
        const Sample& pad=m.pads[i];
        const bool expected=sensors[i].modeTransition && expectedModeTransition(kinds[i],extensions[i],pad.kind,pad.extension);
        if(kinds[i]!=pad.kind || extensions[i]!=pad.extension) {
            if(kinds[i]!=pad.kind && kinds[i]>=Kind::GamePad) forget(i);
            if(i==source && !expected) lost=true;
            kinds[i]=pad.kind;
            extensions[i]=pad.extension;
            inputs[i]=inputs[5+i]={};
            if(i==0) { touchArmed=false; touchHeld=true; }
        }
        bool good=frame[i].result==Read::Good;
        read(i,i,pad.supported(),good,pad.buttons,Plus|Minus);
        read(i+5,i,pad.supported(),good,pad.extra,Plus|Minus);
    }
    for(int p=0;p<gcPorts;p++) {
        const auto& port=current[p];
        if(port.present!=ports[p].present || port.wired!=ports[p].wired || port.wavebird!=ports[p].wavebird) {
            if(ports[p].present) forget(5+p);
            inputs[10+p]={};
            if(source==gcSource0+p) lost=true;
        }
        read(10+p,gcSource0+p,port.present,fresh,port.buttons,Plus);
    }
    ports=current;
    const bool sampled=frame[0].result==Read::Good;
    const Touch t=frame[0].sample.touch;
    const bool edge=sampled && t.down && !touchHeld && t.valid;
    if(sampled) {
        touchHeld=t.down;
        if(!t.down) touchArmed=true;
    }
    auto hit=[&](int x0,int x1,int y0,int y1=479) {
        return edge && inBox(t.x,t.y,x0,x1,y0,y1);
    };
    auto seed=[&] {
        if(source>=gcSource0) buttons.update(ports[source-gcSource0].buttons);
        else if(source>=0) {
            buttons.update(m.pads[source].buttons);
            extra.update(m.pads[source].extra);
        }
    };
    auto clearSticks=[&] { left.reset(); right.reset(); l.reset(); r.reset(); };
    auto go=[&](Page next) {
        const Page old=page;
        const MotionTab oldTab=motionTab;
        const Kind familyKind=source>=0 && source<5?m.pads[source].kind:Kind::Unknown;
        const bool wiimoteFamily=wiimoteMenuFamily(familyKind);
        if(old==Page::Menu && next!=Page::Menu && next!=Page::Live)
            menuOrigin=focus;
        page=next;
        gcHolding=false;
        progress=0;
        for(auto& k:inputs) if(k.timing) k.blocked=true;
        if(touchHeld) touchArmed=false;
        buttons.reset(); extra.reset(); clearSticks();
        if(old==Page::Motion && next!=Page::Motion) {
            resetMotionTests();
            motionTab=MotionTab::Tilt;
            motionFromLive=false;
        }
        if(next==Page::Live) { source=-1; menuOrigin=0; }
        if(next==Page::Buttons) seed();
        if(next==Page::Lcd) lcd.begin(time);
        else lcd.running=false;
        if(next!=Page::Summary && !(next==Page::Touch && old==Page::Summary)) grid.begin();
        if(next==Page::Menu) {
            focus=old==Page::Motion?(wiimoteFamily?motionTabMenuCell(oldTab):2):menuOrigin;
            if(old==Page::Live) focus=menuOrigin=0;
            if(!menuCellAvailable(focus,m)) focus=0;
        } else if(next==Page::Ports) {
            focus=0;
            for(int p=0;p<gcPorts;p++) if(ports[p].present) { focus=p; break; }
        }
        return activePage(old) || lost ? Action::Stop : Action::None;
    };
    // A new touch on a Wiimote-family channel tab locks that
    // source (Monitor reported it) and opens Tests directly on Boutons.
    if(page==Page::Live && m.touched>=1 && m.touched<=4) {
        if(!m.pads[m.touched].supported()) return Action::None;
        source=m.touched;
        menuOrigin=0;
        resetMotionTests();
        motionTab=MotionTab::Tilt;
        return go(Page::Menu);
    }
    if(page==Page::Live) {
        if(shortcut>=gcSource0) source=shortcut;
        else if(shortcut>=0) {
            source=!m.locked ? shortcut : m.selected;
            if(source<0 || source>=gcSource0 || !m.pads[source].supported()) source=shortcut;
        } else if(hit(testsX0,testsX1,testsY0,testsY1)) {
            source=m.selected;
            if(source<0 || source>=gcSource0 || !m.pads[source].supported()) source=-1;
        } else if(hit(motionX0,motionX1,motionY0,motionY1)) {
            const int chosen=m.selected;
            if(chosen<0 || chosen>=gcSource0 || !m.pads[chosen].supported() ||
               !motionAvailable(m.pads[chosen].kind)) return Action::None;
            source=chosen;
            resetMotionTests();
            motionTab=MotionTab::Tilt;
            motionFromLive=true;
            return go(Page::Motion);
        }
        return source>=0 ? go(Page::Menu) : Action::None;
    }
    if(page==Page::Connection) {
        if(shortcut>=0) {
            const bool sourceAvailable=source>=1 && source<=4 &&
                m.pads[source].supported() && m.pads[source].kind!=Kind::Pro;
            return go(sourceAvailable?Page::Menu:Page::Live);
        }
        return Action::None;
    }
    if(lost || !available(Page::Buttons,m)) return go(Page::Live);
    if(page==Page::Touch) {
        if(shortcut>=0 || (press&B) ||
           (sampled && touchArmed && grid.update(t,time))) {
            grid.update({},time);
            return go(Page::Summary);
        }
        return Action::None;
    }
    if(page==Page::Lcd) {
        if((press&B) || shortcut>=0) return go(Page::Menu);
        auto result=sampled && touchArmed ? lcd.touch(t.down,t.valid,time) : LcdAction::None;
        if(result==LcdAction::None) result=lcd.button(press,time);
        return lcd.running ? Action::None : go(Page::Menu);
    }
    if(page==Page::Motion) press=fronts[0]|fronts[source];
    if((page!=Page::Buttons && (press&B))
       || (hit(0,backX1,backY0)) || shortcut>=0)
        return go(page==Page::Menu || (motionFromLive && shortcut<0) ? Page::Live : Page::Menu);
    auto openTab=[&](MotionTab tab) {
        const bool switching=page==Page::Motion;
        if(switching) {
            // Keep the references and the gestures between the three
            // Motion tabs of the same device; interrupt the running
            // timers and re-arm the filters.
            tilt.cancelTimers();
            gyro={};
            pointer.reset();
            details=false;
            mplusRequested=false;
        } else {
            resetMotionTests();
        }
        motionTab=tab;
        if(!switching) go(Page::Motion);
        if(tab==MotionTab::Tilt) return switching?Action::Stop:Action::None;
        if(tab==MotionTab::Point) return Action::StartIR;
        mplusRequested=true;
        return Action::StartMotion;
    };
    if(page==Page::Motion && source>=1 && source<=4) {
        const unsigned rp=fronts[source];
        const unsigned gp=fronts[0];
        const bool rLeft=(rp&Left)!=0, rRight=(rp&Right)!=0;
        const bool gLeft=(gp&Left)!=0, gRight=(gp&Right)!=0;
        const bool rA=(rp&A)!=0, gA=(gp&A)!=0;
        const bool actionA=rA||gA;
        const bool rOne=(rp&One)!=0, gX=(gp&X)!=0;
        const SensorSample& sensor=sensors[source];
        if(motionTab==MotionTab::Point) {
            pointer.update(sensor.valid,sensor.pointerValid,
                           sensor.pointerX,sensor.pointerY,sensor.timestamp,time);
        }
        // Effective tab change: touch, Wiimote or GamePad Left/Right with wrap.
        int wanted=-1;
        if(edge) {
            for(int i=0;i<3;i++)
                if(inBox(t.x,t.y,tabX0[i],tabX1[i],tabY0,tabY1)) { wanted=i; break; }
        }
        if(wanted<0) {
            const bool left=(rLeft||gLeft) && !(rRight||gRight);
            const bool right=(rRight||gRight) && !(rLeft||gLeft);
            if(left) wanted=(int(motionTab)+2)%3;
            else if(right) wanted=(int(motionTab)+1)%3;
        }
        if(wanted>=0 && wanted!=int(motionTab))
            return openTab(static_cast<MotionTab>(wanted));
        // Details toggle: remote 1, GamePad X or touch, Tilt and MotionPlus only.
        const bool detailsTouch=hit(detailsX0,detailsX1,detailsY0,detailsY1);
        const bool detailsButton=(rOne||gX) && (motionTab==MotionTab::Tilt ||
                                                motionTab==MotionTab::MotionPlus);
        const bool detailsAllowed=motionTab!=MotionTab::Point;
        if(detailsAllowed && ((detailsTouch) || detailsButton)) {
            if(details) {
                details=false;
                // Keep acquired direction markers, forget running timers.
                tilt.cancelTimers();
            } else {
                details=true;
            }
            return Action::None;
        }
        if(details) return Action::None; // A and the shortcuts are ignored.
        const bool actionTap=hit(actionX0,853,actionY0);
        if(motionTab==MotionTab::Tilt) {
            if((actionA || actionTap) && remotePose.visible()) tilt={};
            return Action::None;
        }
        if(motionTab==MotionTab::Point) {
            if(actionA || actionTap) pointer.reset();
            return Action::None;
        }
        // MotionPlus: entry requests once, A/touch retries after failure,
        // A during the request is ignored, A after confirmation sets reference.
        if(sensor.blocked || sensor.restoring) return Action::None;
        if(!mplusRequested) {
            if(actionA || actionTap) {
                mplusRequested=true;
                return Action::StartMotion;
            }
            return Action::None;
        }
        if(sensor.mplsPhase==MotionSensorPhase::Failed) {
            if(actionA || actionTap) return Action::StartMotion;
            return Action::None;
        }
        if(sensor.mplsPhase==MotionSensorPhase::Confirmed) {
            center=(actionA || actionTap) && !gyro.pending;
            return Action::None;
        }
        return Action::None;
    }
    if(page==Page::Motion && !source) {
        if((press&X) || hit(detailsX0,detailsX1,detailsY0)) details=!details;
        else center=!details && ((press&A) || hit(actionX0,853,actionY0));
        return Action::None;
    }
    if(page==Page::Menu || page==Page::Ports) {
        const bool picking=page==Page::Ports;
        const int count=picking?gcPorts:menuCells;
        const Kind kind=source>=0 && source<5?m.pads[source].kind:Kind::Unknown;
        const bool wiimoteMenu=!picking && wiimoteMenuFamily(kind);
        int cell=-1;
        if(!picking && source<5 && ((press&(X|One)) || hit(resumeX0,resumeX1,backY0))) return Action::Colour;
        if(hit(actionX0,853,actionY0)) press|=A;
        if(!picking) {
            if(!menuCellAvailable(focus,m)) focus=0;
            // Shared destination table: unavailable cells are skipped by the
            // D-pad, touching a dimmed cell does nothing, and A or touch opens
            // the focused cell directly.
            if(edge && menuHit(t.x,t.y,cell) && cell<count) {
                if(!menuCellAvailable(cell,m)) return Action::None;
                focus=cell;
            } else {
                const bool left=(press&Left)&&!(press&Right);
                const bool right=(press&Right)&&!(press&Left);
                if(left||right) {
                    const int row=focus/menuCols, col=focus%menuCols;
                    const int nextCol=col+(right?1:-1);
                    if(nextCol>=0 && nextCol<menuCols) {
                        const int candidate=row*menuCols+nextCol;
                        if(candidate>=0 && candidate<count &&
                           menuCellAvailable(candidate,m)) focus=candidate;
                    }
                }
                const bool up=(press&Up)&&!(press&Down);
                const bool down=(press&Down)&&!(press&Up);
                if(up||down) {
                    const int col=focus%menuCols;
                    int row=focus/menuCols;
                    const int step=up?-1:1;
                    for(int attempt=0;attempt<menuRows;attempt++) {
                        row=(row+step+menuRows)%menuRows;
                        const int candidate=row*menuCols+col;
                        if(candidate>=0 && candidate<count &&
                           menuCellAvailable(candidate,m)) {
                            focus=candidate;
                            break;
                        }
                    }
                }
                if(!(press&A)) return Action::None;
                if(!menuCellAvailable(focus,m)) return Action::None;
            }
        } else if(edge && !(press&A)) {
            for(int i=0;i<4;i++) {
                int x=portX+i%2*portStepX,y=portY+i/2*portStepY;
                if(hit(x,x+portW-1,y,y+portH-1)) cell=i;
            }
            if(cell<0) return Action::None;
            focus=cell;
        } else {
            if(press&(Left|Right)) focus^=1;
            if(press&(Up|Down)) focus=(focus+count+((press&Up)?-2:2))%count;
            if(!(press&A)) return Action::None;
        }
        if(picking) {
            if(!ports[focus].present) return Action::None;
            source=gcSource0+focus;
            menuOrigin=0;
            return go(Page::Menu);
        }
        if(!menuCellAvailable(focus,m)) return Action::None;
        if(wiimoteMenu) {
            const auto& dest=wiimoteMenuDestination(focus);
            if(dest.hasTab) return openTab(dest.tab);
        }
        const Page target=menuPage(focus,kind);
        return go(target);
    }
    const bool main=hit(actionX0,853,actionY0) || (page!=Page::Buttons && (press&A));
    const bool middle=hit(resumeX0,resumeX1,backY0) || (press&X);
    const bool good=source>=gcSource0 ? fresh : frame[source].result==Read::Good;
    if(page==Page::Buttons) {
        if(main) { buttons.reset(); extra.reset(); }
        if(good || main) seed();
    } else if(page==Page::Sticks) {
        if(hit(resumeX0,resumeX1,backY0) || (fronts[0]&X) ||
           (allFronts[source]&(X|One))) clearSticks();
        else if(main) { left.startRest(time); right.startRest(time); }
        left.due(time); right.due(time);
        if(good) {
            if(source>=gcSource0) gcMeasure(source,time);
            else measure(m,source,time);
        }
    } else if(page==Page::Summary && (middle || main)) {
        if(main) grid.begin();
        return go(Page::Touch);
    } else if(main) {
        if(page==Page::LcdIntro) return go(Page::Lcd);

        if(page==Page::Rumble && available(page,m)) return Action::Pulse;
        if(page==Page::Speaker) return Action::Play;
    }
    return Action::None;
}
}
