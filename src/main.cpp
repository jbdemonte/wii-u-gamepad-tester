#include "app.hpp"
#include "connection.hpp"
#include "display.hpp"
#include "hardware.hpp"
#include "sd_export.hpp"
#include "session.hpp"
#include "test_view.hpp"
#include <coreinit/time.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <vpad/input.h>
#include <array>
#include <cstdint>


using namespace testpad;
using namespace testpad::diag;

uint64_t millis() { return OSTicksToMilliseconds(OSGetTime()); }

int main(int, char**) {
    Display display;
    if(!display.open()) return 1;
    KPADInit();
    WPADEnableURCC(TRUE);
    static App app;
    app.start(millis());
    auto storage=makeSdCsvFileSystem();
    app.finish.load(storage);
    auto& hardware=app.hardware;
    auto& session=app.session;
    auto& monitor=app.monitor;
    auto& connection=app.connection;
    TestView testView;
    bool foreground=true, quit=false;
    int view=-1,frames=0;
    uint64_t start=0;
    while(!quit) {
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            switch(event.type) {
            case SDL_QUIT: quit=true; break;
            case SDL_APP_WILLENTERBACKGROUND:
                app.suspend(millis());
                view=-1;
                foreground=false;
                testView=TestView{};
                break;
            case SDL_APP_DIDENTERFOREGROUND:
                if(!foreground) app.resume(millis());
                foreground=true;
                break;
            }
        }
        if(quit) break;
        if(!foreground) { SDL_Delay(16); continue; }
        const uint64_t now=millis();
        Readings in;
        VPADReadError error{};
        in.count=VPADRead(VPAD_CHAN_0,&in.pad,1,&error);
        in.error=error;
        auto& touch=in.pad.tpNormal;
        if(in.count==1 && !error && touch.touched && touch.validity==VPAD_VALID) {
            VPADTouchData calibrated{};
            VPADGetTPCalibratedPointEx(VPAD_CHAN_0,VPAD_TP_854X480,&calibrated,&touch);
            calibrated.touched=touch.touched;
            touch=calibrated;
        }
        for(int i=0;i<4;i++) {
            KPADError err{};
            in.counts[i]=KPADReadEx(KPADChan(WPAD_CHAN_0+i),&in.channels[i],1,&err);
            in.errors[i]=err;
        }
        if(session.page==Page::Connection && connection.monitoring() &&
           session.source>=1 && session.source<=4 && connection.probeDue(now)) {
            WPADExtensionType type{};
            in.probe=WPADProbe(WPADChan(WPAD_CHAN_0+session.source-1),&type);
        }
        in.adapter=hardware.gameCube();
        if(app.update(now,in)) {
            const std::string csv=connection.buildCsv(APP_VERSION);
            auto fs=makeSdCsvFileSystem();
            const auto result=diag::ConnectionController::exportCsv(fs,csv);
            connection.reportExport(result.ok,result.displayPath,result.error);
        }
        app.finish.save(storage,now,session.page==Page::Menu,connection.monitoring());
        display.wiiBlack=app.finish.wii;
        display.wiiuBlack=app.finish.wiiu;
        if(session.page==diag::Page::Live)
            display.draw(monitor,session,hardware);
        else
            testView.draw(display,monitor,session,hardware,app.pulseAction,app.pulseSuccess,&connection);
        canvas.flush();
        SDL_RenderPresent(display.renderer);
        if(session.viewIndex()!=view) {
            view=session.viewIndex();
            frames=0;
            start=now;
        }
        ++frames;
        auto end=millis();
        if(end-start>=1000) {
            session.fps[view]=frames*1000.f/(end-start);
            start=end;
            frames=0;
        }
    }
    hardware.shutdown();
    KPADShutdown();
    return 0;
}
