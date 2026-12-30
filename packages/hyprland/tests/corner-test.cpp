// The corner of a window and the room it leaves an app (dynos/Corner.hpp).
#include "Corner.hpp"

#include <cstdio>

int main() {
    int        failed = 0;
    const auto OK     = [&](const char* what, bool good, double seen) {
        failed += !good;
        std::printf("%s %s: %.4f\n", good ? "OK    " : "FAILED", what, seen);
    };
    double worst = 0, wasted = 0, sameDepth = 0;
    for (double radius = 4; radius <= 64; radius += 1) {
        for (double power = 2; power <= 5; power += 0.1) {
            const double REACH = Dynos::cornerOf(radius, power, 2000, 1000), ROOM = Dynos::cornerRoom(REACH, power);
            worst     = std::max(worst, Dynos::cornerInset(REACH, power, ROOM) - ROOM);              // the corner of the app outside the curve
            wasted    = std::max(wasted, ROOM * 0.99 - Dynos::cornerInset(REACH, power, ROOM * 0.99) + 1e-9 > 0 ? 1.0 : 0.0); // would less do?
            sameDepth = std::max(sameDepth, std::abs(ROOM - radius * (1 - std::sqrt(0.5))));
        }
    }
    OK("nothing of the app is outside the curve", worst < 1e-9, worst);
    OK("with less room something is", wasted == 0, wasted);
    OK("the room is r(1 - sqrt(1/2)) however the corner bends", sameDepth < 1e-9, sameDepth);
    OK("a window of dynOS leaves", std::abs(Dynos::cornerRoom(Dynos::cornerOf(32, 3.022, 900, 600), 3.022) - 9.3726) < 1e-3, Dynos::cornerRoom(Dynos::cornerOf(32, 3.022, 900, 600), 3.022));
    OK("a small one less", Dynos::cornerRoom(Dynos::cornerOf(32, 3.022, 90, 60), 3.022) < 4, Dynos::cornerRoom(Dynos::cornerOf(32, 3.022, 90, 60), 3.022));
    return failed;
}
