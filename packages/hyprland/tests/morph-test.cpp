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
                std::printf("%d %.12g %.12g %.12g %.12g %.12g %.12g %.12g\n", i, S.x, S.y, S.width, S.height, S.radius, Morph::ink(i / 1000.0), Morph::part(S, W, H));
            }
        return 0;
    }

    int        failed = 0;
    const auto OK     = [&](const char* what, bool good, double seen) {
        failed += !good;
        std::printf("%s %s: %.4f\n", good ? "OK    " : "FAILED", what, seen);
    };
    double round = 0, turns = 0, jump = 0, past = 0, opens = 0, closes = 0, last = 0, turned = 0;
    for (const auto& [W, H, CORNER, X, Y] : MENUS) {
        const auto BORN = Morph::at(Morph::BORN, W, H, CORNER, X, Y);
        round           = std::max({round, std::abs(BORN.width - Morph::SEED), std::abs(BORN.height - BORN.width), std::abs(BORN.radius - BORN.width / 2), std::abs(BORN.x + BORN.width / 2 - X), std::abs(BORN.y + BORN.height / 2 - Y)});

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
    }
    OK("born as a circle about its point", round < 1e-9, round);
    OK("it never turns back on its way", turns == 0, turns);
    OK("and never goes past its end", past <= 0, past);
    OK("no frame takes more than a quarter of the way", jump < 0.25, jump);
    OK("it is there at the end, one way and the other", last <= Morph::FINE, last);
    OK("closed on its way it turns around without a jump", turned < 1e-9, turned);
    OK("it is open in less than half a second", opens < 0.5, opens);
    OK("and gone sooner", closes < opens, closes);
    return failed;
}
