// Where a window opens, and which windows share a gap: PlacesLaw.hpp.   c++ -std=c++26 -I../dynos places-test.cpp && ./a.out
#include "PlacesLaw.hpp"

#include <cstdio>
#include <random>

using namespace Dynos;
static int  failed = 0;
static void say(const char* what, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", what);
    failed += !good;
}
static bool inside(const SArea& a, const SArea& free) {
    return a.x >= free.x - 0.01 && a.y >= free.y - 0.01 && a.x + a.w <= free.x + free.w + 0.01 && a.y + a.h <= free.y + free.h + 0.01;
}

int main() {
    const SArea FREE = {0, 56, 1536, 828};
    const auto  middle = [&](double w, double h) { return SArea{FREE.x + (FREE.w - w) / 2, FREE.y + (FREE.h - h) / 2, w, h}; };

    say("Firefox that lost its size has no wish", noWish(500, 200, 500, 200) && noWish(500, 200, 500, 200.5) && noWish(200, 200, 500, 120));
    say("nor has who asks for what nobody has said", noWish(200, 200, 1, 1) && !noWish(200, 240, 1, 1));
    say("a calculator has one", !noWish(300, 420, 280, 360) && !noWish(300, 420, 1, 1));
    const auto U = usual(FREE);
    say("the usual size is large and fits", U.w > 1000 && U.h > 600 && U.w < FREE.w && U.h < FREE.h);

    const auto ONE = openAt(middle(860, 560), {}, FREE, false);
    say("the first window opens in the middle", ONE == middle(860, 560));
    const auto TWO = openAt(ONE, {ONE}, FREE, true);
    say("its sister lies one step beside it", std::abs(TWO.x - ONE.x - PLACE_STEP) < 0.01 && std::abs(TWO.y - ONE.y - PLACE_STEP) < 0.01);
    const SArea LEFT = {6, 62, 759, 816}, NEXT = openAt(middle(700, 600), {LEFT}, FREE, false);
    say("beside a half there is room, and it goes there", !meet(NEXT, LEFT) && inside(NEXT, FREE));
    std::vector<SArea> many;
    bool               all = true;
    for (int i = 0; i < 25; ++i) {
        const auto AT = openAt(middle(860, 560), many, FREE, i % 2);
        all           = all && inside(AT, FREE) && std::ranges::none_of(many, [&](const auto& each) { return std::abs(each.x - AT.x) < PLACE_SAME && std::abs(each.y - AT.y) < PLACE_SAME; });
        many.push_back(AT);
    }
    say("of 25 windows none hides another, and all are on the screen", all);
    const SArea FULL = {6, 62, 1524, 816};
    say("one that fills the screen stays there, over another that does", openAt(FULL, {FULL}, FREE, true) == FULL);
    say("one that was outside comes back", inside(openAt({2000, -50, 600, 400}, {}, FREE, true), FREE));
    std::mt19937                           random(7);
    std::uniform_real_distribution<double> wide(200, 1700), high(150, 1000), at(-300, 1800);
    all = true;
    for (int i = 0; i < 20000; ++i) {
        std::vector<SArea> others;
        for (int k = 0; k < i % 7; ++k)
            others.push_back({at(random), at(random), wide(random), high(random)});
        const SArea W = {at(random), at(random), wide(random), high(random)}, AT = openAt(W, others, FREE, i % 2);
        all = all && AT.w == W.w && AT.h == W.h && AT.x >= 5.99 && AT.y >= 61.99 && (W.w > 1524 || AT.x + W.w <= 1530.01) && (W.h > 816 || AT.y + W.h <= 878.01);
    }
    say("whatever lies there, it begins on the screen and keeps its size", all);

    SPlaces places;
    places.keep({"firefox", 500, 200, {100, 20, 1200, 700}});
    places.keep({"org.gnome.TextEditor", 700, 520, {50, 60, 800, 600}});
    places.keep({"firefox", 700, 500, {300, 200, 700, 500}});
    places.keep({"firefox", 500, 200, {110, 20, 1000, 700}});
    say("an app keeps one place for each size it asks for", places.all.size() == 3 && places.same("firefox", 500, 200)->box.w == 1000 && places.same("firefox", 700, 500)->box.w == 700);
    say("its last place is the newest", places.last("firefox")->box.x == 110 && !places.last("nobody") && !places.same("firefox", 1, 1));
    SPlaces again;
    again.read("broken\nfirefox\tx\n" + places.text());
    say("it is the same after it was written down", again.text() == places.text() && again.all.size() == 3);
    for (int i = 0; i < 500; ++i)
        again.keep({"app" + std::to_string(i), 1, 1, {0, 0, 10, 10}});
    say("it does not grow for ever", again.all.size() == PLACES_KEPT && again.last("app499"));

    const auto  E = [](const SArea& part, const SArea& free) { return edgesOf(areaOf(part, free)); };
    const auto  A = E({0, 0, 0.5, 1}, FREE), B = E({0.5, 0, 0.5, 1}, FREE);
    std::vector<SNeighbour> two{{.was = B, .leastW = 300, .leastH = 200}};
    link(A, two);
    auto to = A;
    to[2] += 150;
    const auto WIDER = stretched(A, to, two), OTHER = moved(two[0], A, WIDER);
    say("the right half gives what the left one takes", WIDER == to && OTHER[0] == B[0] + 150 && OTHER[1] == B[1] && OTHER[2] == B[2] && OTHER[3] == B[3]);
    say("and the gap stays as it is", std::abs(OTHER[0] - WIDER[2] - PART_GAP) < 0.01);
    to[2] = A[2] + 2000;
    const auto MOST = stretched(A, to, two);
    say("but it keeps the least it needs", std::abs(moved(two[0], A, MOST)[2] - moved(two[0], A, MOST)[0] - 300) < 0.01);
    to = A;
    to[0] += 80, to[1] += 50;
    say("the edge of the screen belongs to nobody else", moved(two[0], A, stretched(A, to, two)) == B && stretched(A, to, two) == to);

    const auto              Q1 = E({0, 0, 0.5, 0.5}, FREE), Q2 = E({0, 0.5, 0.5, 0.5}, FREE);
    std::vector<SNeighbour> three{{.was = Q2, .leastW = 100, .leastH = 100}, {.was = B, .leastW = 100, .leastH = 100}};
    link(Q1, three);
    to = Q1;
    to[2] -= 90, to[3] += 40;
    const auto N = stretched(Q1, to, three), D = moved(three[0], Q1, N), R = moved(three[1], Q1, N);
    say("a quarter takes the one below and the half beside it along", D[1] == Q2[1] + 40 && D[2] == Q2[2] - 90 && D[3] == Q2[3] && R[0] == B[0] - 90 && R[1] == B[1] && R[3] == B[3]);
    std::vector<SNeighbour> far{{.was = {900, 300, 1200, 600}, .leastW = 10, .leastH = 10}};
    link(A, far);
    say("a window that lies anywhere is not touched", !far[0].goes());

    const auto HALF = areaOf({0, 0, 0.5, 1}, FREE);
    const auto MORE = grown(HALF, 150, 0, FREE);
    say("a shortcut widens the left half to the right only", MORE.x == HALF.x && MORE.w == HALF.w + 150 && MORE.y == HALF.y && MORE.h == HALF.h);
    const auto LESS = grown({HALF.x + HALF.w + PART_GAP, HALF.y, HALF.w, HALF.h}, -100, 0, FREE);
    say("and the right half shrinks away from the gap", LESS.w == HALF.w - 100 && std::abs(LESS.x + LESS.w - (FREE.x + FREE.w - PART_GAP)) < 0.01);
    const auto MID = grown({400, 300, 300, 200}, 40, 20, FREE);
    say("any other window grows around its middle", MID.x == 380 && MID.w == 340 && MID.y == 290 && MID.h == 220);
    say("but not out of the screen", inside(grown({FREE.x + 20, 300, 600, 200}, 5000, 5000, FREE), FREE));
    return failed;
}
