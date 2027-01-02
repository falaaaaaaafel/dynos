#include "OverviewLaw.hpp"
#include <cstdio>

static int bad = 0;
static void ok(const char* name, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", name);
    bad += !good;
}

int main() {
    using L = Dynos::COverviewLaw;
    ok("the overview begins to dissolve as a whole, and is gone at the end", L::there(0) == 1 && L::there(L::SECONDS) < 1e-9 && L::there(9) < 1e-9);
    bool less = true, soft = true;
    for (double t = 0, before = 1; t <= L::SECONDS; t += 1 / 60.0) {
        less   = less && L::there(t) <= before;
        soft   = soft && before - L::there(t) < 0.2;
        before = L::there(t);
    }
    ok("less of it is there in each frame, and no frame takes more than a fifth", less && soft);
    bool whole = true, same = true, roomy = true;
    for (const double SCALE : {1.0, 1.25, 1.5, 5.0 / 3, 2.0})
        for (int x = -300; x < 900; x += 7) {
            const auto FROM = L::from({x + 0.0, x / 3.0}, SCALE), SIZE = L::size({800, 560}, SCALE);
            whole = whole && FROM.x == std::floor(FROM.x) && FROM.y == std::floor(FROM.y) && SIZE.x == std::floor(SIZE.x);
            same  = same && std::round(x * SCALE) - FROM.x == L::air(SCALE);
            roomy = roomy && L::air(SCALE) >= std::ceil((36 + 9) * SCALE); // range and offset of the shadow (hyprland.lua)
        }
    ok("a portrait begins at a whole pixel", whole);
    ok("the window begins at the same pixel of each", same);
    ok("its shadow is not cut off", roomy);
    return bad != 0;
}
