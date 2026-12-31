// The formulas of Newton.hpp against a plain step-by-step simulation of the same laws (Runge-Kutta, 1 µs steps
// would be exact enough; 10 µs is). Prints OK or FAILED for each, like the other tests.
#include "Newton.hpp"

#include <cstdio>
#include <functional>

using namespace Newton;
static int failed = 0;

static void check(const char* what, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", what);
    failed += !good;
}

static SState simulate(SState s, double t, const std::function<double(SState)>& pull) {
    const double H = 1e-5;
    for (double done = 0; done < t - H / 2; done += H) {
        const SState A = {s.v, pull(s)}, B0 = {s.x + A.x * H / 2, s.v + A.v * H / 2}, B = {B0.v, pull(B0)};
        const SState C0 = {s.x + B.x * H / 2, s.v + B.v * H / 2}, C = {C0.v, pull(C0)}, D0 = {s.x + C.x * H, s.v + C.v * H}, D = {D0.v, pull(D0)};
        s = {s.x + H / 6 * (A.x + 2 * B.x + 2 * C.x + D.x), s.v + H / 6 * (A.v + 2 * B.v + 2 * C.v + D.v)};
    }
    return s;
}

static bool near(double a, double b, double by) {
    return std::abs(a - b) <= by;
}

int main() {
    const SWorld EARTH;
    bool         good = true;
    for (const double ZETA : {0.2, 0.42, 0.66, 0.82, 1.0, 1.7}) {
        for (const double T : {0.02, 0.13, 0.4, 0.9}) {
            const SSpring S = {.omega = 17, .zeta = ZETA};
            const auto    A = S.at({-120, 800}, T), B = simulate({-120, 800}, T, [&](SState s) { return -17 * 17 * s.x - 2 * ZETA * 17 * s.v; });
            good &= near(A.x, B.x, 1e-3) && near(A.v, B.v, 1e-1);
        }
    }
    check("springs: position and speed match the simulation", good);

    good = true;
    for (const double V : {500., 1500., 6000.}) {
        const auto S = slideOf(EARTH, V);
        for (const double PART : {0.2, 0.7, 0.99}) {
            const double T = std::floor(S.ends() * PART * 1e5) / 1e5;
            const auto   A = S.at(T), B = simulate({0, V}, T, [&](SState s) { return -EARTH.friction * EARTH.g() - s.v / EARTH.film; });
            good &= near(A.x, B.x, 1e-2) && near(A.v, B.v, 1e-1);
        }
        good &= near(S.at(S.ends()).v, 0, 1e-6) && near(S.at(S.ends() + 9).x, S.length(), 1e-9);
        std::printf("       thrown at %4.0f px/s: slides %3.0f px in %.2f s\n", V, S.length(), S.ends());
    }
    check("sliding: matches the simulation and stops where friction says", good);

    const double H = 60, V = jumpTo(EARTH, H);
    check("falling: a jump reaches its height (energy is kept)", near(V * V / (2 * EARTH.g()), H, 1e-9));
    std::printf("       a jump of %.0f px takes %.2f s\n", H, 2 * V / EARTH.g());

    SWorld slow;
    slow.tempo      = 1;
    const auto ICON = springOf(slow, 56, GLASS), WINDOW = springOf(slow, 56 * 16, GLASS);
    check("size: 16 times as large is 4 times as slow", near(ICON.omega / WINDOW.omega, 4, 1e-9));
    SWorld moon;
    moon.gravity = 1.62;
    moon.tempo   = 1;
    check("the Moon: slower by the root of its gravity", near(springOf(slow, 300, GEL).omega / springOf(moon, 300, GEL).omega, std::sqrt(9.80665 / 1.62), 1e-9));
    bool quick = true, small = true, leap = false;
    for (const auto& m : {GLASS, GEL, STEEL})
        for (double size = 20; size < 1600; size *= 1.1) {
            const double OWN = springOf(slow, size, m).omega, NOW = springOf(EARTH, size, m).omega;
            quick = quick && NOW >= OWN && NOW <= OWN * EARTH.tempo + 1e-9;
            small = small && (OWN < QUICK * EARTH.tempo || NOW == OWN);
            leap  = leap || (NOW > OWN && NOW / M_E / 60 > 0.23); // the most of its way from one picture to the next, at 60 Hz
        }
    check("the tempo: what is large is quicker, what was quick stays as it is", quick && small);
    check("the tempo: a movement and never a leap", !leap);
    SWorld calm;
    calm.amount = 0;
    check("calm: nothing goes past its goal", near(springOf(calm, 300, RUBBER).zeta, 1, 1e-9));
    for (const auto& [name, m, size] : {std::tuple{"window 900x600", GLASS, 735.}, {"panel 340x420", GEL, 378.}, {"icon 56x56", RUBBER, 56.}}) {
        const auto S = springOf(EARTH, size, m);
        std::printf("       %-15s period %.2f s, goes past by %4.1f%%\n", name, 2 * M_PI / S.omega, 100 * std::exp(-M_PI * S.zeta / std::sqrt(1 - S.zeta * S.zeta)));
    }
    std::puts(failed ? "Some tests failed." : "All passed.");
    return failed != 0;
}
