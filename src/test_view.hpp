#pragma once
#include "connection.hpp"
#include "display.hpp"
#include "hardware.hpp"
#include "session.hpp"
#include "words.hpp"

namespace testpad {
class TestView {
public:
    void observe(const diag::Session&,const Hardware&);
    void draw(Display&,const Monitor&,const diag::Session&,const Hardware&,diag::Action,bool,
              const diag::ConnectionController* connection=nullptr);
private:

    std::array<std::array<Vec3f,96>,2> history{};
    int samples=0, head=0, extension=-1;
    uint64_t lastSample=0;
    bool pulseFailed=false;
    int lastSource=-1;
    int lastTab=-1;
    void motion(Display&,const Monitor&,const diag::Session&,const Hardware&);
};
}
