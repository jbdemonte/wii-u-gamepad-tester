#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace testpad;
using namespace testpad::diag;
struct Bounds {
    float x0,x1,y0,y1;
    const char* name;
    static void check(void* arg,const Vertex* v,int n) {
        auto& b=*static_cast<Bounds*>(arg);
        for(int i=0;i<n;i++) {
            XY q=v[i].p;
            if(!(q.x>=b.x0 && q.x<=b.x1 && q.y>=b.y0 && q.y<=b.y1)) {
                std::fprintf(stderr,"%s: %.3f,%.3f outside %.1f..%.1f, %.1f..%.1f\n",
                    b.name,q.x,q.y,b.x0,b.x1,b.y0,b.y1);
                std::exit(1);
            }
        }
    }
};
int main() {
    static Canvas c;
    c.sink=Bounds::check;
    constexpr float rad=.01745329252f;
    Sample sample;
    sample.left={-1,1}; sample.right={1,-1};
    auto draw=[&](Scene scene,Kind k,Mat3 pose,Vec3 t,Bounds clip) {
        c.target=&clip;
        scene.draw(c,k,pose,t,sample,1,true,false);
        c.flush();
    };
    Scene pad{427,270,128,6,Mat3::identity()};
    for(int x=0;x<360;x+=12) for(int y=0;y<360;y+=12) for(int z=0;z<360;z+=12) {
        auto pose=wiimoteMultiply(wiimoteFlatRotation(),Mat3::identity().rotate(rad*x,rad*y,rad*z));
        pad.scale=pad.fitPad(pose);
        draw(pad,Kind::GamePad,pose,{},{24,830,139.999f,398.001f,"GamePad"});
    }
    for(int a=-90;a<=90;a+=6) for(int b=0;b<360;b+=6) {
        float ca=std::cos(a*rad);
        Mat3 pose=poseFromUp({std::sin(b*rad)*ca,std::cos(b*rad)*ca,std::sin(a*rad)});
        for(int m:{-1,1}) {
            auto k=m<0?Kind::Nunchuk:Kind::Remote;
            auto p=wiimoteMultiply(yawWorld(m*9),pose);
            draw({427,272,150},k,p,{m*.74f,0,0},{198,656,76,404,"Live"});
            draw({427,291,126},k,p,{m*.8f,0,0},{194,660,120,404,"Tilt"});
            draw({137,186,92},k,p,{m*.5f,0,0},{24,250,72,304,"Menu"});
        }
        draw({139,266,110},Kind::Remote,pose,{},{24,254,76,404,"Classic"});
    }
}
