#pragma once
#include <array>
#include <cstdint>
namespace testpad {
struct XY { float x,y; };
struct Vertex { XY p; unsigned rgb; uint8_t alpha=255; };
struct Canvas {
    using Sink=void(*)(void*,const Vertex*,int);
    Sink sink=nullptr;
    void* target=nullptr;
    float pixel=1;
    int count=0;
    std::array<Vertex,8190> buffer;
    void flush();
    void tri(Vertex,Vertex,Vertex);
    void quadrangle(Vertex a,Vertex b,Vertex c,Vertex d) { tri(a,b,c); tri(c,d,a); }
    void polygon(const XY*,int,unsigned,unsigned,uint8_t alpha=255,bool fringe=true);
    void rect(float x,float y,float w,float h,float r,unsigned c,unsigned bottom=~0u,uint8_t alpha=255);
    void ellipse(XY,float,float,unsigned,float rotation=0,bool halo=false);
    void arc(XY,float,float,float width,unsigned,float begin=0,float end=6.2831853f,float rotation=0);
    void line(XY,XY,float,unsigned);
    void bezier(XY,XY,XY,XY,float,unsigned);
};
}
