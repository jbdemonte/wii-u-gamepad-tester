#pragma once

namespace testpad {
// Map edges, not widths, so adjoining touch cells meet at every resolution.
struct Resolution {
    int width=854, height=480;
    static constexpr Resolution tv(int w,int h) {
        if(w==1920 && h==1080) return {1920,1080};
        if(w==854 && h==480) return {854,480};
        return {1280,720};
    }
    constexpr int x(int value) const { return (value*width+(value<0?-427:427))/854; }
    constexpr int y(int value) const { return (value*height+(value<0?-240:240))/480; }
    constexpr int logicalWidth(int pixels) const { return (pixels*854+width-1)/width; }
};
}
