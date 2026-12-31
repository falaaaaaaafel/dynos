// Which part of the screen a window gets: PartLaw.hpp.   c++ -std=c++2c -I../dynos part-test.cpp -o part-test && ./part-test
#include "PartLaw.hpp"

#include <cmath>
#include <cstdio>
#include <random>

using namespace Dynos;
static int  failed = 0;
static void say(const char* what, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", what);
    failed += !good;
}
static bool near(double a, double b) {
    return std::abs(a - b) < 1e-6;
}

int main() {
    const SArea SCREEN = {0, 0, 1280, 800}, FREE = {0, 52, 1280, 660}, LEFT = {0, 0, 0.5, 1}, RIGHT = {0.5, 0, 0.5, 1};
    say("in the middle nothing is asked for", !partAt(640, 400, SCREEN) && !partAt(10, 400, SCREEN) && !partAt(640, 799, SCREEN));
    say("the sides are halves", partAt(0, 400, SCREEN) == LEFT && partAt(1279, 400, SCREEN) == RIGHT);
    say("the top is all of it", partAt(640, 0, SCREEN) == PART_ALL);
    say("corners are quarters, from both of their edges",
        partAt(0, 5, SCREEN) == SArea{0, 0, 0.5, 0.5} && partAt(100, 0, SCREEN) == SArea{0, 0, 0.5, 0.5} && partAt(1279, 20, SCREEN) == SArea{0.5, 0, 0.5, 0.5} &&
            partAt(1200, 1, SCREEN) == SArea{0.5, 0, 0.5, 0.5} && partAt(0, 790, SCREEN) == SArea{0, 0.5, 0.5, 0.5} && partAt(1279, 799, SCREEN) == SArea{0.5, 0.5, 0.5, 0.5});
    say("the bottom belongs to the Dock", !partAt(100, 799, SCREEN) && !partAt(1200, 799, SCREEN));
    say("on a second screen the edges are its own", partAt(1280, 400, {1280, 0, 1920, 1080}) == LEFT && !partAt(1279, 400, {1280, 0, 1920, 1080}));

    const auto A = areaOf(LEFT, FREE), B = areaOf(RIGHT, FREE), C = areaOf({0, 0, 0.5, 0.5}, FREE), D = areaOf({0, 0.5, 0.5, 0.5}, FREE), ALL = areaOf(PART_ALL, FREE);
    say("two halves lie one gap apart, and one gap from the edges", near(A.x, 6) && near(A.x + A.w + PART_GAP, B.x) && near(B.x + B.w, 1274) && near(A.w, B.w) && near(A.y, 58) && near(A.y + A.h, 706));
    say("two quarters fill a half", near(C.y, A.y) && near(C.y + C.h + PART_GAP, D.y) && near(D.y + D.h, A.y + A.h) && near(C.w, A.w));
    say("all of it is all of it", near(ALL.x, 6) && near(ALL.w, 1268) && near(ALL.y, 58) && near(ALL.h, 648));
    double sum = 0;
    for (int i = 0; i < 3; ++i)
        sum += areaOf({i / 3.0, 0, 1 / 3.0, 1}, FREE).w;
    say("three thirds fill the width", near(sum + 4 * PART_GAP, 1280));

    double at = 643, length = 631;
    settle(at, length, 900, 1e9, 6, 1274);
    say("an app that cannot be so small comes back into the screen", near(length, 900) && near(at, 374));
    at = 6, length = 631;
    settle(at, length, 0, 400, 6, 1274);
    say("one that cannot be so large stands in the middle", near(length, 400) && near(at, 121.5));
    at = 6, length = 631;
    settle(at, length, 100, 2000, 6, 1274);
    say("and every other one is not touched", near(length, 631) && near(at, 6));

    std::mt19937 dice(4);
    bool         held = true;
    for (int i = 0; i < 2000; ++i) {
        const auto   R = [&](double a, double b) { return std::uniform_real_distribution(a, b)(dice); };
        const SArea  NOW = {R(-50, 900), R(0, 300), R(300, 1268), R(200, 648)};
        const double X = NOW.x + R(0, NOW.w), Y = NOW.y + R(0, NOW.h), W = R(200, 1000), H = R(150, 600);
        const auto   NEXT = carriedAway(X, Y, NOW, W, H);
        held = held && X >= NEXT.x - 1e-9 && X <= NEXT.x + NEXT.w + 1e-9 && Y >= NEXT.y && Y < NEXT.y + NEXT.h && near((X - NEXT.x) / W, (X - NOW.x) / NOW.w) && (Y - NOW.y > H - 1 || near(Y - NEXT.y, Y - NOW.y));
    }
    say("carried away it is as large as before, and the pointer still holds it at the same place", held);
    std::printf(failed ? "%d failed.\n" : "All passed.\n", failed);
    return failed > 0;
}
