#include "app.hpp"
#include "test_view.hpp"
#include <png.h>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include <cmath>
using namespace testpad;
using namespace testpad::diag;

static void save(SDL_Surface* surface,const std::string& path) {
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    image.width=surface->w;
    image.height=surface->h;
    image.format=PNG_FORMAT_RGBA;
    if(!png_image_write_to_file(&image,path.c_str(),0,surface->pixels,surface->pitch,nullptr))
        std::abort();
}
struct Worst {
    int value=0;
    const char* page="";
    void record(int n,const char* name) { if(n>value) { value=n; page=name; } }
};
// Count connected gold marks on the actual renderer, excluding the legend.
static int marks(SDL_Surface* surface) {
    int w=surface->w,h=surface->h;
    std::vector<unsigned char> gold(w*h);
    for(int y=output.y(72);y<output.y(404);y++) {
        auto row=static_cast<Uint8*>(surface->pixels)+surface->pitch*y;
        for(int x=output.x(24);x<output.x(684);x++) {
            auto p=row+4*x;
            gold[y*w+x]=p[0]>220 && p[1]>=155 && p[1]<225 && p[2]<100;
        }
    }
    int total=0;
    std::vector<int> stack;
    for(int i=0;i<w*h;i++) if(gold[i]) {
        ++total;
        gold[i]=0;
        stack.push_back(i);
        while(!stack.empty()) {
            int p=stack.back();
            stack.pop_back();
            for(int q:{p-1,p+1,p-w,p+w,p-w-1,p-w+1,p+w-1,p+w+1}) if(gold[q]) {
                gold[q]=0;
                stack.push_back(q);
            }
        }
    }
    return total;
}
// Include disabled controls as well. If the full set is disjoint, so is
// every subset enabled by connection state, hardware or the current tab.
static void controls(Page page) {
    SDL_Rect zones[16];
    int count=0;
    auto add=[&](int x,int y,int w,int h) {
        SDL_Rect r{x,y,w,h};
        if(x<0 || y<0 || x+w>854 || y+h>480) std::abort();
        for(int i=0;i<count;i++) if(SDL_HasIntersection(&r,&zones[i])) std::abort();
        zones[count++]=r;
    };
    if(page==Page::Lcd || page==Page::Touch) return;
    if(page==Page::Live) {
        for(int i=0;i<6;i++) add(tabStart+i*tabStep,tabTop,tabWidth,tabHeight);
        add(motionX0,motionY0,motionX1-motionX0+1,motionY1-motionY0+1);
        add(testsX0,testsY0,testsX1-testsX0+1,testsY1-testsY0+1);
        return;
    }
    add(0,backY0,backX1+1,480-backY0);
    add(resumeX0,backY0,resumeX1-resumeX0+1,480-backY0);
    add(actionX0,actionY0,854-actionX0,480-actionY0);
    if(page==Page::Motion || page==Page::Connection)
        for(int i=0;i<3;i++) add(tabX0[i],tabY0,tabX1[i]-tabX0[i]+1,tabY1-tabY0+1);
    if(page==Page::Menu) for(int i=0;i<10;i++)
        add(menuX+i%2*menuStepX,menuY+i/2*menuStepY,menuW,menuH);
    if(page==Page::Ports) for(int i=0;i<4;i++)
        add(portX+i%2*portStepX,portY+i/2*portStepY,portW,portH);
}
static Worst vertices,batches,copies;
static void run(Display& d,int extension,int cell,const char* name,Page expected,bool capture) {
    auto owner=std::make_unique<App>();
    App& a=*owner;
    fake::gMplsActive[0]=false;
    auto has=[&](const char* tag){return std::strstr(name,tag)!=nullptr;};
    fake::gDpd[0]=false;
    fake::gSpeakerEnabled[0]=has("occupe");
    fake::gSpeakerControlResult[0]=has("erreur_son")?-1:0;
    fake::gSpeakerCb[0]=nullptr;
    fake::gMotorEnabledGlobal=!has("sans_moteur");
    fake::gBatteryLevel[0]=4;
    a.start(0);
    TestView view;
    Readings r;
    r.count=extension!=-2;
    r.pad.battery=4;
    r.pad.direction={{1,0,0},{0,1,0},{0,0,1}};
    r.pad.accelerometer.acc={0,-1,0};
    auto& k=r.channels[0];
    if(extension>=0) {
        r.counts[0]=1;
        k.extensionType=extension;
        k.acc={0,-1,0};
        k.nunchuk.acc={0,-1,0};
        k.mplus.dir=r.pad.direction;
        k.mplus.vel={1.f/12,-.25f,.5f};
        k.mplus.angles={.125f,-.25f,.5f};
        k.posValid=1;
    }
    uint64_t now=0;
    auto step=[&](int count=1) {
        while(count--) {
            ++r.adapter.sequence;
            if(a.update(now+=16,r)) {
                bool ok=has("export_ok");
                a.connection.reportExport(ok,ok?"sd:/wiiu/gamepad-tester/connection-0001.csv":"",ok?"":"mount failed");
            }
        }
    };
    auto tap=[&](int x,int y) {
        step(17);
        r.pad.tpNormal={1,0,x,y};
        step();
        r.pad.tpNormal={};
        step();
    };
    step(3);
    if(extension>=0) {
        if(extension==31) k.pro.hold=16;
        else k.hold=0x800;
        step();
        k.pro.hold=k.hold=0;
        step();
    }
    if(std::strstr(name,"noir") || std::strstr(name,"blanc")) {
        tap(750,435);
        tap(300,440);
        tap(90,440);
    }
    if(extension==-3) {
        r.adapter.available=r.adapter.hasReport=true;
        r.adapter.status=GameCubeAdapterStatus::Ready;
        r.adapter.report[0]=0x21;
        r.adapter.report[1]=0x14;
        for(int i=4;i<8;i++) r.adapter.report[i]=128;
        step(3);
        r.adapter.report[3]=1;
        step(66);
        r.adapter.report[3]=0;
        step();
    } else if(cell!=-1) tap(750,435);
    if(cell>=0) tap(menuX+menuStepX*(cell%2)+30,menuY+menuStepY*(cell/2)+25);
    if(cell==5 && extension>=0 && !std::strstr(name,"echec")) fake::gMplsActive[0]=true;
    if(cell==3 && !has("echec")) fake::gDpd[0]=true;
    if(!has("demande")) step(20);
    if(has("bloque")) {
        tap(720,90);
        step(320);
        if(!a.hardware.sensorUnavailable(1)) std::abort();
    }
    if(has("longue")) {
        // Long frame gaps produce timed events without simulating millions of frames.
        for(int i=0;i<12;i++) {
            now+=3600000;
            step();
        }
        if(a.connection.eventCount()<7 || a.connection.elapsedMs()<43200000) std::abort();
    }
    if(has("deconnectee")) { r.errors[0]=-9; step(20); }
    if(has("sans_wiimote")) { k.extensionType=31; step(20); }
    if(has("sans_cable")) { r.adapter.report[1]=0x10; step(3); }
    if(has("cibles")) {
        for(int i=0;i<4;i++) {
            k.pos={i&1?pointerTargetX:-pointerTargetX,i&2?pointerTargetY:-pointerTargetY};
            step(23);
        }
        if(!(a.session.done[1]&8)) std::abort();
    }
    if(has("gestes")) {
        step(32);
        for(int i=0;i<4;i++) {
            float sign=i%2?.6f:-.6f;
            k.acc={i<2?sign:0,-.8f,i<2?0:sign};
            step(55);
            k.acc={0,-1,0};
            step(30);
        }
        if(!(a.session.done[1]&4)) std::abort();
    }
    if(has("rotation")) {
        k.mplus.dir=r.pad.direction={{0,0,1},{0,1,0},{-1,0,0}};
        step(3);
        if(!(a.session.done[extension<0?0:1]&(extension<0?4:32))) std::abort();
    }
    if(has("secousse")) { k.acc.y=-1.38f; step(); }
    if(has("inclinee")) { k.acc={1,0,0}; step(); }
    if(has("invalide")) { k.mplus.dir={}; r.pad.direction={}; step(); }
    if(has("attente")) { k.acc.y=-1.4f; tap(720,440); }
    if(has("perdu")) { k.posValid=0; step(); }
    if(has("repos")) { tap(720,440); step(has("termine")?264:75); }
    if(std::strncmp(name,"port_",5)==0) {
        r.adapter.status=GameCubeAdapterStatus(name[5]-'0');
        step();
    }
    if(has("mode_vibre")) tap(430,95);
    if(has("mode_son")) tap(700,95);
    if(has("effet")) {
        tap(720,440);
        int frames=has("termine")?90:has("actif")?6:0;
        for(int i=0;i<frames;i++) {
            auto phase=a.hardware.speaker(1).phase;
            if(phase==SpeakerPhase::Starting || phase==SpeakerPhase::Stopping) fake::fireSpeaker(0,0);
            step();
        }
    }
    if(has("sans_signal")) {
        tap(170,40);
        tap(60,440);
        r.errors[0]=-9;
        step();
    }
    if(has("inconnu")) { r.count=0; r.error=-9; k.extensionType=32; step(); }
    if(has("gc_seule")) {
        r.adapter.available=r.adapter.hasReport=true;
        r.adapter.report[0]=0x21;
        r.adapter.report[1]=0x14;
        step();
    }
    if(std::strstr(name,"echec")) step(320);
    if(has("inclinaison_geste")) {
        step(24);
        k.acc={.5f,-.866f,0};
        step(24);
    }
    if(has("fini") || has("coche")) {
        if(extension<0) r.pad.hold=0x6ffff;
        else k.pro.hold=0x3ffff;
        step();
        r.pad.hold=k.pro.hold=0;
        step();
        if(a.session.buttonCount()!=16) std::abort();
        if(has("coche")) tap(90,440);
    }
    d.wiiBlack=a.finish.wii;
    d.wiiuBlack=a.finish.wiiu;
    if(std::strstr(name,"details")) tap(detailsX0+20,440);
    if(std::strstr(name,"bilan")) {
        r.pad.hold=0x2000;
        step();
        r.pad.hold=0;
        step();
    }
    if(has("confirmation")) tap(720,440);
    if(has("export_")) tap(310,440);
    if(expected==Page::Lcd) {
        tap(715,435);
        if(has("mire")) for(int i=0;i<name[4]-'0';i++) tap(427,220);
    }
    if(has("nunchuk_complet")) {
        k.hold=0x1f1f; k.nunchuk.hold=0x6000; step();
        k.hold=k.nunchuk.hold=0; step();
        if(a.session.buttonCount()!=12) std::abort();
    }
    if(has("boutons_classique")) {
        k.hold=0x1f1f; k.classic.hold=0xffff; step();
        k.hold=k.classic.hold=0; step();
        if(a.session.buttonCount()!=24) std::abort();
    }
    if(expected==Page::Summary) { r.pad.hold=0x4000; step(); }
    if(expected==Page::Sticks && !has("repos")) {
        step(130);
        for(int i=0;i<128;i++) {
            float t=i*.13f;
            r.pad.leftStick=k.pro.leftStick=k.classic.leftStick=k.nunchuk.stick={std::cos(t),std::sin(t)};
            r.pad.rightStick=k.pro.rightStick=k.classic.rightStick={-std::cos(t),-std::sin(t)};
            step();
        }
    }
    if(has("fini") || has("boutons_classique")) {
        r.pad.leftStick=k.pro.leftStick=k.classic.leftStick={-1,0};
        r.pad.rightStick=k.pro.rightStick=k.classic.rightStick={1,0};
        step();
    }
    if(has("repos_termine") && !(a.session.done[1]&2)) std::abort();
    if(has("mire5") && !(a.session.done[0]&16)) std::abort();
    if(expected==Page::Summary && !(a.session.done[0]&32)) std::abort();
    if(has("effet_termine") && !(a.session.done[1]&(cell==6?64:128))) {
        auto sp=a.hardware.speaker(1);
        std::fprintf(stderr,"cell %d speaker %d err %d packets %d\n",cell,int(sp.phase),sp.error,int(sp.packetsSent));
        ++d.overlaps;
    }
    if(has("bilan") && !a.connection.summaryShown()) std::abort();
    if(has("details") && !a.session.details) std::abort();
    if(has("noir") && !a.finish.wii) std::abort();
    if(has("blanc") && a.finish.wiiu) std::abort();
    if(has("bilan") && !(a.session.done[1]&(1<<4))) std::abort();
    if(has("confirmation") && !a.connection.confirmPending()) std::abort();
    if(has("export_ok") && !a.connection.exportSucceeded()) std::abort();
    if(has("export_ko") && a.connection.exportError().empty()) std::abort();
    if(has("attente") && !a.session.gyro.pending) std::abort();
    if(a.session.page!=expected) {
        std::fprintf(stderr,"%s: page %d au lieu de %d\n",name,int(a.session.page),int(expected));
        std::exit(2);
    }
    controls(expected);
    d.scenario=name;
    if(has("details")) {
        for(int i=0;i<96;i++) {
            k.acc.x=r.pad.accelerometer.acc.x=.32f*std::sin(i*.1f);
            k.nunchuk.acc.z=.38f*std::cos(i*.1f);
            step();
            view.observe(a.session,a.hardware);
        }
    }
    auto draw=[&] {
        if(expected==Page::Live) d.draw(a.monitor,a.session,a.hardware);
        else view.draw(d,a.monitor,a.session,a.hardware,a.pulseAction,a.pulseSuccess,&a.connection);
        canvas.flush();
        SDL_RenderFlush(d.renderer);
    };
    draw();
    d.measurements=0;
    draw();
    if(d.measurements) {
        std::fprintf(stderr,"%s: %d mesures sur la deuxième image\n",name,d.measurements);
        ++d.overlaps;
    }
    if(has("gyroscope") && !has("details")) {
        if(d.displayedNumbers.at({180,216})!="+30.0" || d.displayedNumbers.at({180,297})!="+45" ||
           d.displayedNumbers.at({180,316})!="-90") std::abort();
    }
    if(capture && output.height==480 && !std::strcmp(name,"connexion")) {
        // Several seconds of changing counters must reuse the same glyphs.
        size_t warm=0;
        for(int i=0;i<80;i++) {
            step(10);
            view.draw(d,a.monitor,a.session,a.hardware,a.pulseAction,a.pulseSuccess,&a.connection);
            canvas.flush();
            SDL_RenderFlush(d.renderer);
            if(i==39) warm=d.labels.size();
        }
        if(d.labels.size()>warm+3) std::abort();
    }
    if(capture && (has("fini") || has("boutons_classique") || has("nunchuk_complet"))) {
        int n=marks(d.surface);
        if(n!=a.session.buttonCount()) {
            std::fprintf(stderr,"%s %d: %d marques distinctes\n",name,output.height,n);
            ++d.overlaps;
        }
    }
    vertices.record(d.vertices,name);
    batches.record(d.batches,name);
    copies.record(d.copies,name);
    if(capture) {
        std::string base=std::string("build-host/preview/")+name+"-";
        save(d.surface,base+std::to_string(output.height)+".png");
        if(output.height==1080) {
            auto* reduced=SDL_CreateRGBSurfaceWithFormat(0,854,480,32,SDL_PIXELFORMAT_RGBA32);
            SDL_SoftStretchLinear(d.surface,nullptr,reduced,nullptr);
            save(reduced,base+"drc.png");
            SDL_FreeSurface(reduced);
        }
    }
    a.hardware.shutdown();
    // Complete any outstanding simulated SDK callback before the next App.
    fake::fireSpeaker(0,0);
}
int main() {
    const char* ids[]={"ja","en","fr","de","it","es","zh","ko","nl","pt","ru","tw"};
    const char* lang=std::getenv("LANG_ID");
    int errors=0;
    for(int i=0;i<languageCount;i++) {
        bool capture=!std::strcmp(ids[i],lang?lang:"fr");
        for(auto resolution:{Resolution{854,480},Resolution{1280,720},Resolution{1920,1080}}) {
            if(!capture && resolution.height!=480) continue;
            output=resolution;
            Display d;
            d.previewLanguage=Language(i);
            if(!d.open() || d.language!=Language(i)) {
                std::fprintf(stderr,"Police indisponible %s: %s\n",ids[i],SDL_GetError());
                return 1;
            }
            auto shot=[&](int ext,int cell,const char* name,Page page) {
                run(d,ext,cell,name,page,capture);
            };
            shot(1,-1,"accueil_noir",Page::Live);
            shot(2,-1,"accueil_classique_noir",Page::Live);
            shot(-1,-1,"accueil_gamepad_blanc",Page::Live);
            shot(31,-1,"accueil_pro_blanc",Page::Live);
            shot(1,2,"inclinaison_geste",Page::Motion);
            shot(-1,2,"details_gamepad",Page::Motion);
            shot(5,5,"details_gyroscope",Page::Motion);
            shot(6,5,"gyroscope_nunchuk",Page::Motion);
            shot(0,5,"echec_motionplus",Page::Motion);
            shot(-1,0,"boutons_gamepad_fini",Page::Buttons);
            shot(31,0,"boutons_pro_fini",Page::Buttons);
            shot(-3,0,"boutons_gamecube",Page::Buttons);
            shot(-3,1,"sticks_gamecube",Page::Sticks);
            shot(31,1,"sticks_pro",Page::Sticks);
            shot(-1,1,"sticks_gamepad",Page::Sticks);
            shot(-1,4,"lcd_couleur",Page::Lcd);
            shot(-1,5,"resume_tactile",Page::Summary);
            shot(-2,-1,"sans_manette",Page::Live);
            shot(-1,-1,"accueil_gamepad",Page::Live);
            shot(1,-1,"accueil",Page::Live);
            shot(2,-1,"accueil_classique",Page::Live);
            shot(31,-1,"accueil_pro",Page::Live);
            shot(1,-2,"tests",Page::Menu);
            shot(1,0,"boutons",Page::Buttons);
            shot(1,0,"boutons_nunchuk_complet",Page::Buttons);
            shot(31,0,"boutons_pro_blanc_fini",Page::Buttons);
            shot(-1,0,"boutons_gamepad_blanc_fini",Page::Buttons);
            shot(2,0,"boutons_classique_noir",Page::Buttons);
            shot(2,0,"boutons_classique",Page::Buttons);
            shot(31,0,"boutons_pro",Page::Buttons);
            shot(-1,0,"boutons_gamepad",Page::Buttons);
            shot(1,1,"sticks",Page::Sticks);
            shot(2,1,"sticks_double",Page::Sticks);
            shot(1,2,"inclinaison_prise",Page::Motion);
            shot(1,2,"details",Page::Motion);
            shot(-1,2,"mouvement_gamepad",Page::Motion);
            shot(1,3,"pointeur",Page::Motion);
            shot(1,4,"connexion",Page::Connection);
            shot(1,4,"connexion_bilan",Page::Connection);
            shot(5,5,"gyroscope",Page::Motion);
            shot(1,6,"vibration",Page::Rumble);
            shot(1,7,"son",Page::Speaker);
            shot(1,8,"ports",Page::Ports);
            shot(-1,4,"lcd",Page::LcdIntro);
            shot(-1,5,"tactile",Page::Touch);
            if(resolution.height==480) {
                auto check=[&](int ext,int cell,const char* name,Page page) {
                    run(d,ext,cell,name,page,false);
                };
                check(1,3,"bloque",Page::Motion);
                check(1,3,"echec_ir",Page::Motion);
                check(1,3,"cibles",Page::Motion);
                check(1,2,"gestes",Page::Motion);
                check(-1,2,"rotation_gamepad",Page::Motion);
                check(5,5,"rotation_mpls",Page::Motion);
                check(1,4,"longue",Page::Connection);
                check(1,4,"deconnectee",Page::Connection);
                check(1,4,"sans_wiimote",Page::Connection);
                check(-3,6,"sans_cable",Page::Rumble);
                check(-1,0,"coche",Page::Menu);
                check(31,0,"coche_pro",Page::Menu);
                check(-3,-2,"menu_gamecube",Page::Menu);
                check(1,-1,"sans_signal",Page::Live);
                check(1,-1,"inconnu",Page::Live);
                check(-2,-1,"gc_seule",Page::Live);
                check(1,2,"secousse",Page::Motion);
                check(1,2,"inclinee",Page::Motion);
                check(1,3,"perdu",Page::Motion);
                check(1,3,"demande_ir",Page::Motion);
                check(5,5,"demande_gyro",Page::Motion);
                check(5,5,"invalide",Page::Motion);
                check(-1,2,"invalide_gamepad",Page::Motion);
                check(5,5,"attente",Page::Motion);
                check(1,1,"repos",Page::Sticks);
                check(2,1,"repos_termine",Page::Sticks);
                for(auto name:{"port_0","port_1","port_2","port_3","port_4"}) check(1,8,name,Page::Ports);
                for(auto name:{"mire0","mire1","mire2","mire3","mire4","mire5"}) check(-1,4,name,Page::Lcd);
                for(auto name:{"mode_vibre","mode_son","bilan_confirmation","bilan_export_ok","bilan_export_ko"}) check(1,4,name,Page::Connection);
                for(auto name:{"effet","effet_actif","effet_termine","effet_occupe","effet_erreur_son"}) check(1,7,name,Page::Speaker);
                for(auto name:{"effet_actif","effet_termine","effet_sans_moteur"}) check(1,6,name,Page::Rumble);
            }
            errors+=d.overlaps;
        }
    }
    for(auto w:{vertices,batches,copies}) std::printf("%d (%s) ",w.value,w.page);
    std::puts("");
    return errors || vertices.value>30000 || batches.value>60 || copies.value>250;
}
