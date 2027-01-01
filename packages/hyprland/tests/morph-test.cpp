// The menus of all apps on their way out of a circle and back (dynos/Morph.hpp). With a word behind it, it only says its numbers, for
// morph_law_test.py, which compares them with those of the desktop.
#include "Morph.hpp"

#include <cstdio>

using namespace Dynos;

int main(int argc, char**) {
    const Newton::SWorld WORLD;
    struct {
        double w, h, corner, x, y;
    } const MENUS[] = {{224, 176, 12, 0, 0}, {200, 116, 12, 100, 116}, {224, 400, 12, 230, 250}, {150, 82, 12, 12, 12}, {90, 28, 12, 40, -14}, {560, 420, 12, 300, 470}};
    if (argc > 1) {
        for (const auto& [W, H, CORNER, X, Y] : MENUS)
            for (int i = 0; i <= 1000; ++i) {
                const auto S = Morph::at(i / 1000.0, W, H, CORNER, X, Y);
                std::printf("%d %.12g %.12g %.12g %.12g %.12g %.12g %.12g %.12g\n", i, S.x, S.y, S.width, S.height, S.radius, Morph::ink(i / 1000.0), Morph::part(S, W, H, CORNER), Morph::glass(i / 1000.0));
            }
        return 0;
    }

    int        failed = 0;
    const auto OK     = [&](const char* what, bool good, double seen) {
        failed += !good;
        std::printf("%s %s: %.4f\n", good ? "OK    " : "FAILED", what, seen);
    };
    double round = 0, turns = 0, jump = 0, past = 0, opens = 0, closes = 0, last = 0, turned = 0, out = 0, read = 0;
    for (const auto& [W, H, CORNER, X, Y] : MENUS) {
        // The circle that it was lies on the straight way through its first and its last shape.
        const auto FIRST = Morph::at(0, W, H, CORNER, X, Y);
        const auto WAS   = [](double first, double last) { return last - (last - first) / (1 - Morph::SET); };
        round            = std::max({round, std::abs(WAS(FIRST.width, W) - Morph::SEED), std::abs(WAS(FIRST.height, H) - Morph::SEED), std::abs(WAS(FIRST.x, 0) + Morph::SEED / 2 - X), std::abs(WAS(FIRST.y, 0) + Morph::SEED / 2 - Y)});
        for (double t = 0; t < 1; t += 0.001)
            if (Morph::ink(Morph::opening(WORLD, W, H).at(t).x) >= 1) {
                read = std::max(read, t);
                break;
            }

        const auto   WAY   = Morph::opening(WORLD, W, H);
        const double LASTS = WAY.lasts(), FRAME = 1.0 / 60;
        opens              = std::max(opens, LASTS);
        last               = std::max(last, std::abs(WAY.at(LASTS).x - 1));
        double before      = WAY.at(0).x;
        for (double t = FRAME; t < LASTS; t += FRAME) {
            const double NOW = WAY.at(t).x;
            turns += NOW < before;
            past   = std::max(past, NOW - 1);
            jump   = std::max(jump, NOW - before);
            before = NOW;
        }
        // Closed on its way: it turns around without a jump, whatever its speed was.
        for (double t = 0; t < LASTS; t += LASTS / 20) {
            const auto NOW  = WAY.at(t);
            const auto BACK = Morph::closing(WORLD, W, H, NOW);
            closes          = std::max(closes, BACK.lasts());
            turned          = std::max({turned, std::abs(BACK.at(0).x - NOW.x), std::abs(BACK.at(0).v - NOW.v) / WAY.spring.omega});
            last            = std::max(last, std::abs(BACK.at(BACK.lasts()).x));
        }
        // From where it lies open, and what is on it lies inside its round corners on the whole way.
        const auto SHUT = Morph::closing(WORLD, W, H, {1, 0});
        for (double t = 0; t < SHUT.lasts(); t += FRAME)
            jump = std::max(jump, SHUT.at(t).x - SHUT.at(t + FRAME).x);
        for (int i = 0; i <= 1000; ++i) {
            const auto   S = Morph::at(i / 1000.0, W, H, CORNER, X, Y);
            const double PART = Morph::part(S, W, H, CORNER), R = CORNER * PART, IN = R * Morph::CUT; // the point of its own corner that reaches out most
            const double LEFT = (S.width - W * PART) / 2 + IN, TOP = (S.height - H * PART) / 2 + IN, A = std::max(0.0, S.radius - LEFT), B = std::max(0.0, S.radius - TOP);
            out = std::max(out, std::hypot(A, B) - S.radius);
        }
    }
    OK("it comes out of a circle about its point", round < 1e-9, round);
    OK("it can be read within six pictures", read < 0.1, read);
    OK("it never turns back on its way", turns == 0, turns);
    OK("and never goes past its end", past <= 0, past);
    OK("no frame takes more than a quarter of the way, there and back", jump < 0.25, jump);
    OK("nothing on it reaches over its round corners", out < 1e-9, out);
    OK("it is there at the end, one way and the other", last <= Morph::FINE, last);
    OK("closed on its way it turns around without a jump", turned < 1e-9, turned);
    OK("it is open in less than half a second", opens < 0.5, opens);
    OK("and gone as soon", closes < 0.5, closes);
    return failed;
}
