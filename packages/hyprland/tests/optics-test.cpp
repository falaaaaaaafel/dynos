// The shape and the light of liquid glass against exact results. g++ -std=c++26 -I.. optics-test.cpp
#include "../dynos/Optics.hpp"

#include <print>

using namespace Newton;

static int  failed = 0;
static void check(const char* what, bool good, double a = 0, double b = 0) {
    std::println("{} {} ({:.5f}, {:.5f})", good ? "OK    " : "FAILED", what, a, b);
    failed += !good;
}

int main() {
    const double L = capillary(9.80665);

    // Wide: the exact answer for an endless pane is depth(φ) = l·[f(ANGLE) − f(φ)], f(φ) = ln tan(φ/4) + 2 cos(φ/2).
    const auto WIDE = paneOf(400, 9.80665);
    const auto f    = [](double p) { return std::log(std::tan(p / 4)) + 2 * std::cos(p / 2); };
    double     worst = 0;
    for (int i = 0; i < SPane::N - 6; ++i) {
        const double T = double(i) / (SPane::N - 1), D = WIDE.reach * T * T, P = WIDE.at[i].first;
        // Compared as slope: where it is nearly level, a hair of slope is a long way of depth.
        double lo = 1e-9, hi = ANGLE;
        for (int k = 0; k < 60; ++k)
            (L * (f(ANGLE) - f((lo + hi) / 2)) > D ? lo : hi) = (lo + hi) / 2;
        worst = std::max(worst, std::abs(lo - P));
    }
    check("a wide pane has the exact shape of a puddle, to 0.1 degrees", worst < 0.00175, worst);
    check("a wide pane is as thick as its material says, to 0.01 pixels", std::abs(WIDE.thickness - PANE) < 1e-2, WIDE.thickness, PANE);

    // Tiny: gravity does nothing, and the drop is a piece of a circle with the height a·tan(ANGLE/2).
    const auto TINY = paneOf(1, 9.80665);
    check("a tiny drop is a piece of a circle", std::abs(TINY.thickness - std::tan(ANGLE / 2)) < 2e-3, TINY.thickness, std::tan(ANGLE / 2));
    const double S = std::sin(TINY(0.5).first), C = std::sin(ANGLE) * 0.5;
    check("with the slope of a circle half way in", std::abs(S - C) < 4e-3, S, C);

    // A button of 32 px is a dome that is lower than a circle, a menu of 300 px is level in the middle.
    const auto BUTTON = paneOf(16, 9.80665);
    check("a button is a dome", BUTTON.thickness > 7 && BUTTON.thickness < 16 * std::tan(ANGLE / 2) && BUTTON(8).first > 0.15, BUTTON.thickness, BUTTON(8).first);
    check("the middle of a menu is level", paneOf(150, 9.80665)(80).first < 0.01, paneOf(150, 9.80665)(80).first);
    check("the edge meets the surface at its angle", std::abs(BUTTON.at[0].first - ANGLE) < 1e-6 && BUTTON.at[0].second < 1e-6f, BUTTON.at[0].first, ANGLE);
    bool even = true;
    for (int i = 1; i < SPane::N; ++i)
        even &= BUTTON.at[i].second >= BUTTON.at[i - 1].second && BUTTON.at[i].first <= BUTTON.at[i - 1].first + 1e-6;
    check("it rises evenly to its middle", even);
    check("on the Moon it is thicker by the root of the gravities", std::abs(paneOf(2000, 1.62).thickness / WIDE.thickness - std::sqrt(9.80665 / 1.62)) < 1e-6, paneOf(2000, 1.62).thickness);

    // Light
    check("a level pane bends nothing", bend(0, 15, 6, INDEX[1]) == 0);
    check("a small slope bends by (n-1)·slope", std::abs(bend(0.01, 1, 0, 1.5) - 0.01 * (1 - 1 / 1.5)) < 1e-6);
    check("blue is bent more than red", bend(0.9, 10, 5, INDEX[2]) > bend(0.9, 10, 5, INDEX[0]), bend(0.9, 10, 5, INDEX[0]), bend(0.9, 10, 5, INDEX[2]));
    check("glass throws back 4 % of what comes straight", std::abs(mirror(0, 1.5) - 0.04) < 1e-9, mirror(0, 1.5));
    check("and nearly all of what only grazes it", mirror(1.5690, 1.5) > 0.98, mirror(1.5690, 1.5));

    // Text: whatever is behind the glass
    bool reads = true;
    for (int i = 0; i <= 1000; ++i)
        for (const auto [TEXT, BODY] : {std::pair{0.0123, 0.93}, std::pair{0.913, 0.012}}) {
            const double B = i / 1000.0, V = veil(B, TEXT, BODY, 7), Y = B * (1 - V) + BODY * V, HI = std::max(Y, TEXT), LO = std::min(Y, TEXT);
            reads &= (HI + 0.05) / (LO + 0.05) >= 7 - 1e-9;
        }
    check("text keeps a contrast of 7 over anything from black to white", reads);

    std::println("{}", failed ? "Some tests failed." : "All passed.");
    return failed;
}
