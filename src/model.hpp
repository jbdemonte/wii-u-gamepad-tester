#pragma once
#include "layout.hpp"
#include <array>
#include <cstdint>

namespace testpad {
enum class Kind { Offline, Unknown, GamePad, Remote, Nunchuk, Classic, Pro };
// Hold keeps the last known controller without a new sample, with no expiry.
enum class Read { Good, Wait, Lost, Hold };
enum Button : unsigned {
    A=1, B=2, X=4, Y=8, Left=16, Right=32, Up=64, Down=128,
    Plus=256, Minus=512, L=1024, R=2048, ZL=4096, ZR=8192,
    LS=16384, RS=32768, One=65536, Two=131072, C=262144, Z=524288
};
struct Stick { float x=0, y=0; };
struct Touch { bool down=false, valid=false; int x=0, y=0; };
struct Sample {
    Kind kind=Kind::Offline;
    unsigned buttons=0, extra=0;
    int extension=-1;
    Stick left, right;
    float l=0, r=0;
    Touch touch;
    bool supported() const { return kind>=Kind::GamePad; }
};
struct Input { Read result=Read::Wait; Sample sample; };
using Frame=std::array<Input,5>;
Kind family(int ext);
Sample decode(Kind kind,unsigned base,unsigned attachment=0);
Read classify(int count,int error,int status=0);
struct Point { int x,y; };
Point cursor(Stick stick,int radius);
class Monitor {
    std::array<uint64_t,5> since{};
    bool armed=false;
    int first() const;
public:
    std::array<Sample,5> pads{};
    bool locked=false;
    int selected=-1;
    // Channel actually touched on a new GamePad contact (-1 otherwise):
    // the only event that may lock a Wiimote-family source.
    int touched=-1;
    void resume(uint64_t now);
    void update(const Frame& frame,uint64_t now);
};
}
