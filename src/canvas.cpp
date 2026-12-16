#include "canvas.hpp"
#include <algorithm>
#include <cmath>
namespace testpad {
void Canvas::flush() {
    if(count && sink) sink(target,buffer.data(),count);
    count=0;
}
void Canvas::tri(Vertex a,Vertex b,Vertex c) {
    if(count+3>int(buffer.size())) flush();
    buffer[count++]=a;
    buffer[count++]=b;
    buffer[count++]=c;
}
static unsigned mix(unsigned a,unsigned b,float t) {
    unsigned v=0;
    for(int s:{0,8,16}) v|=unsigned(((a>>s)&255)*(1-t)+((b>>s)&255)*t+.5f)<<s;
    return v;
}
void Canvas::polygon(const XY* p,int n,unsigned a,unsigned b,uint8_t alpha,bool fringe) {
    if(n<3) return;
    float lo=p[0].y,hi=lo,area=0;
    for(int i=0;i<n;i++) {
        XY q=p[(i+1)%n];
        lo=std::min(lo,q.y);
        hi=std::max(hi,q.y);
        area+=p[i].x*q.y-p[i].y*q.x;
    }
    auto vertex=[&](XY v){return Vertex{v,mix(a,b,(v.y-lo)/std::max(.001f,hi-lo)),alpha};};
    auto outer=[&](int i) {
        XY u=p[(i+n-1)%n],v=p[(i+1)%n];
        float x=v.y-u.y,y=u.x-v.x,d=(area>0?pixel:-pixel)/std::max(.001f,std::hypot(x,y));
        Vertex o=vertex(p[i]);
        o.alpha=0;
        o.p={p[i].x+d*x,p[i].y+d*y};
        return o;
    };
    for(int i=0;i<n;i++) {
        int j=(i+1)%n;
        if(i && j) tri(vertex(p[0]),vertex(p[i]),vertex(p[j]));
        if(fringe) quadrangle(vertex(p[i]),vertex(p[j]),outer(j),outer(i));
    }
}
void Canvas::rect(float x,float y,float w,float h,float r,unsigned c,unsigned b,uint8_t a) {
    if(w<=0 || h<=0) return;
    r=std::min({r,w*.5f,h*.5f});
    if(b==~0u) b=c;
    if(r<=0) { quadrangle({{x,y},c,a},{{x+w,y},c,a},{{x+w,y+h},b,a},{{x,y+h},b,a}); return; }
    XY p[28];
    int n=0,m=r<5?2:r<12?3:6;
    for(int i=0;i<4;i++) for(int j=0;j<=m;j++) {
        float t=(i+float(j)/m)*1.57079633f;
        p[n++]={x+((i==0||i==3)?w-r:r)+r*std::cos(t),y+(i<2?h-r:r)+r*std::sin(t)};
    }
    polygon(p,n,c,b,a);
}
static XY polar(XY o,float a,float b,float t,float rot) {
    float x=a*std::cos(t),y=b*std::sin(t);
    return {o.x+x*std::cos(rot)-y*std::sin(rot),o.y+y*std::cos(rot)+x*std::sin(rot)};
}
void Canvas::ellipse(XY o,float a,float b,unsigned c,float rot,bool halo) {
    XY p[48];
    int n=a<5?10:a<18?18:36;
    for(int i=0;i<n;i++) p[i]=polar(o,a,b,i*6.2831853f/n,rot);
    if(!halo) polygon(p,n,c,c);
    else for(int i=0;i<n;i++) tri({o,c,160},{p[i],c,0},{p[(i+1)%n],c,0});
}
void Canvas::arc(XY o,float a,float b,float w,unsigned c,float begin,float end,float rot) {
    int n=std::max(4,int((end-begin)*std::min(12.f,2+std::max(a,b)*.1f)));
    Vertex prev[4]{};
    for(int i=0;i<=n;i++) {
        Vertex v[4];
        int j=0;
        for(float d:{-w/2-pixel,-w/2,w/2,w/2+pixel}) {
            v[j]={polar(o,a+d,b+d,begin+(end-begin)*i/n,rot),c,uint8_t(j==0||j==3?0:255)};
            if(i && j) quadrangle(prev[j-1],prev[j],v[j],v[j-1]);
            j++;
        }
        std::copy_n(v,4,prev);
    }
}
void Canvas::line(XY a,XY b,float w,unsigned c) {
    float t=std::atan2(b.y-a.y,b.x-a.x);
    XY p[10];
    for(int i=0;i<10;i++) p[i]=polar(i<5?b:a,w/2,w/2,t+(i%5-2)*.78539816f+(i>=5?3.14159265f:0),0);
    polygon(p,10,c,c);
}
void Canvas::bezier(XY a,XY b,XY c,XY d,float w,unsigned color) {
    XY prev=a;
    for(int i=1;i<=16;i++) {
        float t=i/16.f,u=1-t;
        auto at=[&](float x,float y,float z,float q){return u*u*u*x+3*u*u*t*y+3*u*t*t*z+t*t*t*q;};
        XY next{at(a.x,b.x,c.x,d.x),at(a.y,b.y,c.y,d.y)};
        line(prev,next,w,color);
        prev=next;
    }
}
}
