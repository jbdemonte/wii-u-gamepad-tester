#include "scene.hpp"
#include "contact.hpp"
#include <cassert>
#include <cmath>
using namespace testpad;
using namespace testpad::diag;
static void check(Vec3 v,Vec3 expected) {
    assert(std::abs(v.x-expected.x)<.01 && std::abs(v.y-expected.y)<.01 && std::abs(v.z-expected.z)<.01);
}
int main() {
    struct Case { Vec3 raw,tip,edge; };
    Case cases[]={
        {{0,-1,0},{0,.616,-.788},{1,0,0}},
        {{-.5,-.866,0},{0,.616,-.788},{.866,-.394,-.308}},
        {{.5,-.866,0},{0,.616,-.788},{.866,.394,.308}},
        {{0,-.866,-.5},{0,.927,-.375},{1,0,0}},
        {{0,-.866,.5},{0,.139,-.990},{1,0,0}}};
    for(auto v:cases) {
        GravityPose g;
        g.update(true,gravityToFrame(v.raw),0,0);
        assert(g.usable());
        auto m=wiimoteMultiply(camera(),g.pose);
        check(m.transform({0,0,1}),v.tip);
        check(m.transform({1,0,0}),v.edge);
        g.update(true,{},0,10);
        assert(!g.fresh && g.usable());
        g.update(true,{0,2,0},20,20);
        assert(g.visible() && !g.usable());
        g.update(true,{0,2,0},20,270);
        assert(!g.visible());
    }
    GravityPose g;
    g.update(true,{.259,-.869,.423},0,0);
    check(g.pose.transform({1,0,0}),{.958,.121,-.259});
    check(g.pose.transform({0,0,1}),{0,.906,.423});
    for(float a:{-30.f,30.f}) {
        GravityPose v;
        v.update(true,{0,-1,0},0,0);
        v.pose=wiimoteMultiply(yawWorld(a),v.pose);
        for(int i=1;i<=8;i++) {
            float before=std::abs(v.pose.m[0][2]);
            v.update(true,{0,-1,0},i,i);
            assert(std::abs(v.pose.m[0][2])<before);
        }
    }
    for(Vec3 rejected:{Vec3{0,1,0},Vec3{1,0,0},Vec3{-1,0,0}}) {
        GravityPose gravity;
        Gestures start;
        for(int ms=0;ms<=1000;ms+=16) {
            gravity.update(true,rejected,ms,ms);
            start.update(gravity);
            assert(!start.reference && start.prompt()==TiltPrompt::TooTilted);
        }
    }
    Gestures gestures;
    g={};
    for(int i=0;i<=500;i+=20) {
        g.update(true,{.259,-.869,.423},i,i);
        gestures.update(g);
    }
    assert(gestures.reference && std::abs(gestures.refPitch-25)<.2);
    GyroPose p;
    Mat3 id=Mat3::identity();
    p.update(true,true,id,nullptr,false);
    p.update(true,true,{{{1,0,0},{0,.94,.342},{0,-.342,.94}}},nullptr,false);
    check(p.pose.transform({0,0,1}),{0,.94,-.342});
    p.update(true,true,{{{.94,0,-.342},{0,1,0},{.342,0,.94}}},nullptr,false);
    check(p.pose.transform({0,0,1}),{-.342,.94,0});
    p.update(true,true,{{{.94,.342,0},{-.342,.94,0},{0,0,1}}},nullptr,false);
    check(p.pose.transform({1,0,0}),{.94,0,-.342});
    Mat3 ref={{{1,-.03,0},{.03,.99,-.13},{.01,.13,.99}}};
    p.update(true,true,ref,nullptr,true);
    assert(p.valid && p.distance<.1);
    p.update(true,true,{{{.99,-.05,-.10},{-.10,.01,-.99},{.05,1,.01}}},nullptr,false);
    assert(p.valid && p.pose.m[2][2]>.94);
    p.update(true,true,{},nullptr,true);
    assert(!p.valid && p.centered);
    // Physical VPAD captures from the reference table. Only the tested axis
    // is constrained because each capture has a different residual tilt.
    struct Capture { Mat3 d; int row,col; float sign; };
    Capture captures[]={
        {{{{.08,-.03,1},{.15,.99,.01},{-.99,.15,.09}}},0,2,1},
        {{{{-.17,-.01,-.99},{-.13,.99,.02},{.98,.13,-.17}}},0,2,-1},
        {{{{-.03,-1,0},{.99,-.03,-.15},{.15,-.01,.99}}},2,0,1},
        {{{{.99,-.05,-.10},{-.10,.01,-.99},{.05,1,.01}}},2,2,1},
        {{{{1,-.01,-.09},{.09,-.01,1},{-.01,-1,-.01}}},2,2,-1},
        {{{{.99,-.03,-.15},{-.04,-1,-.08},{-.15,.09,-.99}}},2,1,-1}};
    for(auto v:captures) {
        p.update(true,true,v.d,nullptr,false);
        assert(p.valid && p.pose.m[v.row][v.col]*v.sign>std::cos(.349066f));
    }
    p.update(true,true,{{{.75,.65,-.11},{-.65,.76,.07},{.12,.02,.99}}},nullptr,false);
    assert(p.valid && std::abs(p.roll-45)<5);
    p.update(true,true,{{{.951,0,0},{0,.951,0},{0,0,.951}}},nullptr,true);
    assert(p.valid && p.distance<.1f);
    p.update(true,true,{{{1,0,0},{.1,1,0},{0,0,1}}},nullptr,false);
    assert(!p.valid && p.centered);
    p.update(false,false,id,&g,false);
    assert(!p.centered);
    p.update(true,true,id,&g,false);
    assert(p.centered && p.valid && p.distance<.1f);
    g.update(true,{0,-1.3,0},520,520);
    p.update(true,true,id,&g,true);
    assert(p.pending && !p.valid);
    p.update(true,false,id,&g,false);
    assert(!p.pending && p.centered);
    p.update(true,true,id,&g,true);
    g.update(true,{0,-1,0},840,840);
    p.update(true,true,ref,&g,false);
    assert(!p.pending && p.valid && p.distance<.1f);
    for(int axis=0;axis<3;axis++) {
        GravityPose v;
        for(int i=0;i<=240;i++) {
            float angle=std::min(i,120)*6.283185307f/120;
            auto gravity=Mat3::identity().rotate(axis==0?angle:0,axis==1?angle:0,axis==2?angle:0).transform({0,-1,0});
            Mat3 previous=v.pose;
            v.update(true,gravity,i*1000/60,i*1000/60);
            float trace=0;
            for(int j=0;j<3;j++) for(int k=0;k<3;k++) trace+=previous.m[j][k]*v.pose.m[j][k];
            assert(trace>1+2*std::cos(.2618f));
        }
        assert(std::abs(std::atan2(v.pose.m[0][2],v.pose.m[1][2]))<.035);
    }
    GravityPose lifted;
    lifted.update(true,{.25882f,-.86895f,.42262f},100,100);
    auto initial=yawWorld(73);
    p.update(true,true,initial,&lifted,true);
    auto transpose=[](Mat3 m) {
        for(int i=1;i<3;i++) for(int j=0;j<i;j++) std::swap(m.m[i][j],m.m[j][i]);
        return m;
    };
    auto local=wiimoteMultiply(transpose(p.base),wiimoteMultiply(yawWorld(40),p.base));
    Mat3 reflect=id;
    reflect.m[0][0]=-1;
    auto delta=wiimoteMultiply(reflect,wiimoteMultiply(transpose(local),reflect));
    float roll=p.roll,pitch=p.pitch;
    p.update(true,true,wiimoteMultiply(delta,initial),&lifted,false);
    assert(p.valid && std::abs(p.distance-40)<.1f);
    assert(std::abs(p.roll-roll)<.1f && std::abs(p.pitch-pitch)<.1f);
    gestures={};
    for(int i=1;i<80;i++) {
        lifted.update(true,{0,-1,0},100+i*16,100+i*16);
        gestures.update(lifted);
    }
    assert(gestures.reference);
    for(int i=80;i<160;i++) {
        lifted.update(true,{.5f,-.866f,0},100+i*16,100+i*16);
        gestures.update(lifted,false);
    }
    assert(std::abs(gestures.relativeRoll)>29 && !gestures.doneCount());
    Contact t;
    t.filter({},0);
    t.change(10);
    assert(!t.filter({true,true,10,10},259).down);
    assert(!t.filter({true,true,10,10},260).down);
    t.filter({},261);
    assert(t.filter({true,true,10,10},262).down);
    t.filter({},263);
    assert(t.filter({true,false,0,0},264).down);
    assert(t.filter({true,true,10,10},265).valid && !t.over(0,0,20,20));
    static Canvas canvas;
    Scene scene{427,272,150};
    for(auto k:{Kind::Nunchuk,Kind::Remote,Kind::GamePad})
        scene.draw(canvas,k,wiimoteFlatRotation(),{},Sample{},1,true,false);
    assert(canvas.count);
}
