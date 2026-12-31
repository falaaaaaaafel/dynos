#include "Parallax.hpp"
#include <cstdio>

static int bad = 0;
static void ok(const char* name, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", name);
    bad += !good;
}

int main() {
    using P = Dynos::CParallax;
    ok("the first desktop shows the beginning", P::place(1) == 0 && P::place(0.4) == 0);
    bool further = true, less = true;
    for (int i = 1; i < 40; ++i) {
        further = further && P::place(i + 1) > P::place(i) && P::place(i + 1) < 1;
        less    = less && P::place(i + 2) - P::place(i + 1) <= P::place(i + 1) - P::place(i) + 1e-12;
    }
    ok("every desktop is further, and never by more than the one before", further && less);
    ok("the first four lie at the same distance", std::abs(P::place(4) - 3 * P::place(2)) < 1e-12 && std::abs(P::place(3) - 2 * P::place(2)) < 1e-12);

    // The windows go `gone` of the screen; the picture goes the same part of its own way, at every moment.
    double off = 0;
    for (int from = 1; from < 9; ++from) {
        P one;
        one.shown(from, 0);
        for (int i = 0; i <= 100; ++i) {
            const double GONE = i / 100.0, NOW = i < 60 ? one.shown(from, -GONE) : one.shown(from + 1, 1 - GONE);
            off = std::max(off, std::abs(NOW - std::lerp(P::place(from), P::place(from + 1), GONE)));
        }
    }
    ok("windows and picture keep one proportion", off < 1e-9);

    // Fingers take desktop 1 to the left by 60 %, then desktop 2 comes in from there. No step may be larger than its cause.
    P      p;
    double last = p.shown(1, 0), most = 0;
    for (int i = 1; i <= 60; ++i) {
        const double now = p.shown(1, -i / 100.0);
        most = std::max(most, std::abs(now - last)), last = now;
    }
    for (int i = 60; i <= 100; ++i) {
        const double now = p.shown(2, 1 - i / 100.0);
        most = std::max(most, std::abs(now - last)), last = now;
    }
    ok("a swipe is one movement", most < 0.01 && last == P::place(2));

    // 2 to 7: the windows come in from the right once, the picture goes all that way with them.
    most = 0;
    bool forward = true;
    for (int i = 0; i <= 100; ++i) {
        const double now = p.shown(7, 1 - i / 100.0);
        most = std::max(most, std::abs(now - last)), forward = forward && now >= last, last = now;
    }
    ok("a leap has no jump in it and does not turn", most < 0.02 && forward && last == P::place(7));

    // The rest of a leap does not come back when the next swipe leaves from there.
    p.shown(7, -0.5);
    ok("after a leap a swipe is like any other", std::abs(p.shown(7, -0.5) - P::place(7.5)) < 1e-12 && p.shown(7, 0) == P::place(7));

    // Back over the first one: a wall.
    P q;
    q.shown(1, 0);
    ok("before the first there is nothing", q.shown(1, 0.4) == 0);
    std::puts(bad ? "FAILED" : "All passed.");
    return bad != 0;
}
