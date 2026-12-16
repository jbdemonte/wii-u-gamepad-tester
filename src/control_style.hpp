#pragma once
namespace testpad {
struct ControlStyle {
    bool held;
    bool tested;
    constexpr int index() const { return int(held)+2*int(tested); }
};
}
