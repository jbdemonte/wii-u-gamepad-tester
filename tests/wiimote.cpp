#include <algorithm>
#include "wiimote.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace testpad::diag;
#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Ligne %d: %s\n",__LINE__,#test); std::exit(1); } } while(0)

namespace {
Vec3 flat() { return {0,-1,0}; }
}
int main() {
    // Adapter: flat stays (0,-1,0), z is flipped towards tip raised, x lateral.
    Vec3 flatFrame=gravityToFrame(flat());
    CHECK(std::fabs(flatFrame.x)<1e-6f && std::fabs(flatFrame.y+1)<1e-6f &&
          std::fabs(flatFrame.z)<1e-6f);
    // X and Z are each inverted exactly once by the adapter.
    Vec3 raw={0.5f,-0.8660254f,-0.3f};
    Vec3 frame=gravityToFrame(raw);
    CHECK(std::fabs(frame.x+0.5f)<1e-6f && std::fabs(frame.y+0.8660254f)<1e-6f &&
          std::fabs(frame.z-0.3f)<1e-6f);
    Vec3 down=frameToBodyDown(frame);
    CHECK(std::fabs(down.x+0.5f)<1e-6f && std::fabs(down.y+0.8660254f)<1e-6f &&
          std::fabs(down.z+0.3f)<1e-6f);

    // Pointer mapping and targets.
    {
        float x=0,y=0;
        PointerTest::mapPoint(-1,-1,x,y);
        CHECK(std::fabs(x-44)<0.01f && std::fabs(y-128)<0.01f);
        PointerTest::mapPoint(1,1,x,y);
        CHECK(std::fabs(x-810)<0.01f && std::fabs(y-352)<0.01f);
        PointerTest::mapPoint(0,0,x,y);
        CHECK(std::fabs(x-427)<0.01f && std::fabs(y-240)<0.01f);
        PointerTest::targetCentre(0,x,y);
        CHECK(std::fabs(x-197.2f)<0.1f && std::fabs(y-184)<0.1f);
        PointerTest::targetCentre(3,x,y);
        CHECK(std::fabs(x-656.8f)<0.1f && std::fabs(y-296)<0.1f);
    }
    {
        PointerTest p;
        uint64_t t=0;
        auto feed=[&](bool present,bool valid,float kx,float ky,uint64_t dt,uint64_t nowExtra=0) {
            t+=dt;
            p.update(present,valid,kx,ky,t,t+nowExtra);
        };
        feed(true,true,-0.6f,-0.5f,16);
        CHECK(p.cursorVisible());
        feed(true,true,-0.6f,-0.5f,140);
        feed(true,true,-0.6f,-0.5f,140);
        CHECK(!p.targets()[0]);
        feed(true,true,-0.6f,-0.5f,20);
        CHECK(p.targets()[0] && p.doneCount()==1);
        CHECK(p.hoverProgress()==1.f);
        // Staying on a reached target never counts it twice.
        feed(true,true,-0.6f,-0.5f,500);
        CHECK(p.doneCount()==1);
        // Partial hover interrupted by moving away restarts from zero.
        feed(true,true,0.6f,-0.5f,200);
        CHECK(p.hovering() && p.hoverTarget()==1);
        feed(true,true,0.6f,-0.5f,200);
        CHECK(p.hovering() && p.hoverProgress()>0.6f && !p.targets()[1]);
        feed(true,true,0,0,16);
        CHECK(!p.hovering());
        feed(true,true,0.6f,-0.5f,180);
        CHECK(!p.targets()[1]);
        feed(true,true,0.6f,-0.5f,120);
        CHECK(!p.targets()[1]);
        feed(true,true,0.6f,-0.5f,180);
        CHECK(p.targets()[1]);
        // Out of field hides the cursor, interrupts hover and never clamps.
        feed(true,true,1.05f,-0.5f,16);
        CHECK(!p.cursorVisible());
        feed(true,true,-0.6f,0.5f,200);
        feed(true,true,1.05f,0.5f,16);
        CHECK(!p.cursorVisible());
        feed(true,true,-0.6f,0.5f,200);
        feed(true,true,-1.01f,0.5f,16);
        CHECK(!p.cursorVisible() && !p.targets()[2]);
        // Invalid, non-finite, stale and missing samples hide and interrupt.
        feed(true,true,-0.6f,0.5f,16);
        CHECK(p.cursorVisible());
        feed(true,false,-0.6f,0.5f,16);
        CHECK(!p.cursorVisible() && !p.hovering());
        feed(true,true,-0.6f,0.5f,16);
        feed(true,true,std::numeric_limits<float>::quiet_NaN(),0.5f,16);
        CHECK(!p.cursorVisible());
        feed(true,true,-0.6f,0.5f,16);
        CHECK(p.cursorVisible());
        feed(true,true,-0.6f,0.5f,16,249);
        feed(true,true,-0.6f,0.5f,16,250); // stale at 250 ms
        CHECK(!p.cursorVisible());
        feed(false,false,0,0,16);
        CHECK(!p.cursorVisible());
        // Reacquire and complete all four targets.
        feed(true,true,-0.6f,0.5f,16);
        for(int i=0;i<3;i++) feed(true,true,-0.6f,0.5f,100);
        CHECK(p.targets()[2]);
        feed(true,true,0.6f,0.5f,16);
        for(int i=0;i<3;i++) feed(true,true,0.6f,0.5f,100);
        CHECK(p.complete() && p.doneCount()==4);
        // Duplicate timestamps do not advance hover time.
        p.reset();
        CHECK(!p.cursorVisible() && p.doneCount()==0);
        t=1000;
        p.update(true,true,-0.6f,-0.5f,1000,1000);
        for(int i=0;i<10;i++) p.update(true,true,-0.6f,-0.5f,1000,1000+20*i);
        CHECK(p.hovering() && p.hoverProgress()==0);
        p.update(true,true,-0.6f,-0.5f,1600,1600);
        CHECK(!p.targets()[0] && p.hoverProgress()==0);
        p.update(true,true,-0.6f,-0.5f,1750,1750);
        p.update(true,true,-0.6f,-0.5f,1900,1900);
        CHECK(p.targets()[0]);
    }

}
