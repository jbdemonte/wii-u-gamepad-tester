#pragma once
#include "model.hpp"
namespace testpad {
struct Contact {
    uint64_t until=0;
    bool held=false,blocked=true;
    Touch origin{},current{};
    void change(uint64_t now) {
        until=now+250;
        blocked=held;
        origin=current={};
    }
    Touch filter(Touch raw,uint64_t now) {
        if(!raw.down) {
            held=blocked=false;
            origin=current={};
        } else {
            if(!held) {
                blocked=blocked || now<until;
                if(!blocked) origin=raw;
            }
            held=true;
            current=blocked?Touch{}:raw;
        }
        return current;
    }
    bool over(int x,int y,int w,int h) const {
        auto inside=[&](Touch t){return t.valid && t.x>=x && t.x<x+w && t.y>=y && t.y<y+h;};
        return inside(origin) && inside(current);
    }
};
}
