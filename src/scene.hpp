#pragma once
#include "canvas.hpp"
#include "pose.hpp"
namespace testpad {
struct Scene {
    float cx,cy,scale,eye=4;
    diag::Mat3 view=diag::camera();
    bool black=false;
    XY project(diag::Vec3 q) const;
    XY point(diag::Mat3,diag::Vec3,diag::Vec3) const;
    void draw(Canvas&,Kind,diag::Mat3,diag::Vec3,const Sample&,int channel,bool plug,bool gray,
              const diag::ButtonTracker* marks=nullptr) const;
    void cable(Canvas&,XY,XY,float bottom) const;
    float fitPad(diag::Mat3) const;
};
}
