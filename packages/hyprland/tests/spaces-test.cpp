// The law of Spaces.hpp, with the movements of real fingers. Prints OK or FAILED for each, like the other tests.
#include "Newton.hpp"
#include "Spaces.hpp"

#include <cstdio>
#include <vector>

using Dynos::CSpaces;
static int failed = 0;

static void check(const char* what, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", what);
    failed += !good;
}

constexpr double FAR = 500, STEP = 1 / 120.0; // units of a desktop; the trackpad reports 120 times a second

// Goes through `speeds` (units/s, for `each` s), waits `rest` s, and says where it lands.
static int swipe(double from, const std::vector<double>& speeds, double each, double rest = 0.008) {
    CSpaces law;
    law.begin();
    double way = from, now = 10;
    for (const double V : speeds)
        for (double t = 0; t < each; t += STEP) {
            way = std::clamp(way + V * STEP, -FAR, FAR);
            law.moved(way, now += STEP);
        }
    return CSpaces::lands(way, law.speed(now + rest), FAR);
}

int main() {
    check("a short flick of 60 units goes on", swipe(0, {1000}, 0.06) == 1 && swipe(0, {-1000}, 0.06) == -1);
    check("a flick after a slow start goes on", swipe(0, {40, 40, 40, 900}, 0.08) == 1);
    check("a slow movement over a third goes back", swipe(0, {170}, 1) == 0);
    check("a slow movement past the middle goes on", swipe(0, {270}, 1) == 1);
    check("fingers that stopped and left: the place decides", swipe(0, {1500, 0}, 0.1) == 0 && swipe(0, {1500, 0}, 0.2, 0.2) == 1);
    check("who turns back goes back", swipe(0, {1200, -900}, 0.25) == 0);
    check("who turns back past the beginning goes to the other side", swipe(0, {600, -1400}, 0.2) == -1);
    check("the chosen part of the way counts", !CSpaces::lands(300, 0, FAR, 0.7) && CSpaces::lands(300, 0, FAR, 0.5) == 1 && CSpaces::lands(110, 0, FAR, 0.2) == 1);
    check("a trembling finger goes nowhere", swipe(0, {30, -30, 20}, 0.05) == 0);
    check("caught on its way and let go: stays", swipe(-150, {0}, 0.1) == 0);
    check("caught on its way and flicked on: one further", swipe(-60, {1400}, 0.12) == 1);

    check("the band gives way as told, less and less, never a whole desktop",
          std::abs(CSpaces::band(0.001) / 0.001 - CSpaces::GIVES) < 0.001 && CSpaces::band(0) == 0 && CSpaces::band(0.5) - CSpaces::band(0.4) < CSpaces::band(0.2) - CSpaces::band(0.1) &&
              CSpaces::band(1) < 0.36 && CSpaces::band(-3) == 0);

    // The spring in px, as the compositor lets it run: it begins with the speed of the fingers and does not pass its goal.
    const Newton::SSpring SPRING = {.omega = CSpaces::omega(1.6), .zeta = 1};
    bool                  same = true, over = false, rests = true;
    for (const double SPEED : {0.0, 500.0, 3000.0, 9000.0, 40000.0})
        for (const double LEFT : {30.0, 700.0, 1536.0}) {
            const double P = CSpaces::start(SPEED, LEFT, SPRING.omega);
            if (SPEED < LEFT * SPRING.omega)
                same = same && std::abs(P * LEFT - SPEED) < 1e-6;
            for (double t = 0; t < 1; t += STEP)
                over = over || SPRING.at({-1, P}, t).x > 1e-9;
            rests = rests && std::abs(SPRING.at({-1, P}, 0.35).x) * LEFT < 2;
        }
    check("the desktops go on at the speed of the fingers", same);
    check("they never pass their place", !over);
    check("they are there within 2 px after 0.35 s", rests);
    check("nothing to go: no speed", CSpaces::start(5000, 0.2, 35) == 0);
    return failed != 0;
}
