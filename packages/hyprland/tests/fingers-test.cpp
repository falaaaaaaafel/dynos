// Three fingers that hold (dynos/Fingers.hpp).
#include "Fingers.hpp"

#include <cmath>
#include <cstdio>
#include <string>

int main() {
    int               failed = 0;
    std::string       log;
    double            x = 0, y = 0, waits = -1, vx = 0, vy = 0;
    bool              window = false;
    Dynos::CFingers   hand({.press = [&] { log += "press "; }, .release = [&] { log += "release "; }, .move = [&](double a, double b) { x += a; y += b; }, .wait = [&](double s) { waits = s; }, .window = [&] { return window; }, .thrown = [&](double a, double b) { vx = a, vy = b; }});
    const auto        OK = [&](const char* what, bool good) {
        failed += !good;
        std::printf("%s %s (%s)\n", good ? "OK    " : "FAILED", what, log.c_str());
        log.clear();
    };
    double     time = 0;
    const auto MOVES = [&](int steps, double each) { for (int i = 0; i < steps; ++i) hand.update(each, 0, time += 0.008); };

    OK("switched off it leaves everything alone", !hand.begin(3, 0) && !hand.update(5, 5, 0.01) && !hand.end(0.02) && log.empty());
    hand.hold(3);
    OK("four fingers are not ours", !hand.begin(4, time) && !hand.update(9, 0, time) && !hand.end(time) && log.empty());

    OK("three fingers land: nothing is pressed yet", hand.begin(3, time) && log.empty() && !hand.down());
    MOVES(4, 1);
    OK("a fourth lands: nothing was pressed, nothing has moved", hand.end(time, true) && log.empty() && x == 0);
    hand.begin(3, time);
    MOVES(20, 1);
    OK("they go on: the button is pressed once, and no way is lost", x == 20 && y == 0 && log == "press " && hand.down());
    hand.begin(3, time += 0.01);
    log.clear();
    hand.end(time += 0.2);
    OK("lifted slowly the button waits for them", waits == Dynos::CFingers::GRACE && log.empty() && hand.down());
    hand.begin(3, time += 0.2);
    MOVES(5, 1);
    OK("they come back and go on with the same button", waits == 0 && x == 25 && log.empty() && hand.down());
    hand.end(time += 0.2);
    hand.waited();
    OK("they stay away: it is let go of, once", log == "release " && !hand.down());
    hand.waited();
    hand.other();
    OK("and not twice", log.empty());

    hand.begin(3, time);
    x = 0;
    MOVES(10, 16); // 2000 px/s, for 0.08 s
    OK("three that set out quickly may be four: nothing is pressed yet", log.empty() && x == 0);
    hand.end(time, true);
    OK("the fourth lands late: nothing was pressed", log.empty() && !hand.down());
    hand.begin(3, time);
    MOVES(13, 16);
    OK("no fourth one comes: they drag, and no way is lost", log == "press " && x == 13 * 16);
    window = true;
    log.clear();
    vx = 0;
    hand.end(time, true);
    OK("a finger more is no throw", vx == 0 && log.empty());
    hand.drop();
    log.clear();

    hand.begin(3, time);
    MOVES(20, 12); // 1500 px/s
    hand.end(time += 0.008);
    OK("a thrown window is free at once", log == "press release ");
    OK("at the speed of the fingers", std::abs(vx - 1500) < 1 && vy == 0);
    vx = 0;
    hand.begin(3, time);
    MOVES(20, 12);
    hand.end(time += 0.12);
    OK("one that came to rest first waits", log == "press " && waits == Dynos::CFingers::GRACE && vx == 0);
    hand.waited();
    log.clear();
    window = false;
    hand.begin(3, time);
    MOVES(20, 12);
    hand.end(time += 0.008);
    OK("text that is selected quickly waits too", log == "press " && waits == Dynos::CFingers::GRACE);
    hand.other();
    OK("one finger moves: the button is let go of before", log == "release ");

    x = 0;
    hand.begin(3, time);
    MOVES(3, 9);
    hand.end(time);
    OK("a flick that is over at once still drags", log == "press " && x == 27);
    hand.waited();
    log.clear();

    hand.begin(3, time);
    MOVES(8, 1);
    hand.other();
    OK("the pointer that three fingers move themselves changes nothing", hand.down());
    hand.begin(4, time);
    OK("a fourth finger ends it", log == "release " && !hand.down());
    hand.begin(3, time);
    MOVES(8, 1);
    hand.drop();
    log.clear();
    MOVES(9, 3);
    hand.end(time);
    OK("after a click with the pad the fingers no longer move anything", log.empty() && !hand.down());
    hand.begin(3, time);
    MOVES(8, 1);
    log.clear();
    hand.hold(0);
    OK("switching it off lets go", log == "release ");
    return failed != 0;
}
