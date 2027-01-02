// Where a window opens and how large, in plain numbers, so that it can be tested alone (tests/places-test.cpp).
// As on a Mac: an app comes back where it was and as large as it was, a second window lies a little beside the first, and
// none lies exactly on another as long as there is room.
#pragma once

#include "PartLaw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace Dynos {
    constexpr double PLACE_STEP  = 28; // from one window to the next
    constexpr double PLACE_SAME  = 20; // closer than that in both directions: one hides the other
    constexpr size_t PLACES_KEPT = 200;

    // What was known when it closed. `ask`: the size the app itself had asked for. One that asks for the same size again does not
    // remember anything, and gets what it had; one that asks for another size remembers by itself, and only gets its place.
    struct SPlace {
        std::string app;
        int         askW = 0, askH = 0;
        SArea       box; // of the app, from the first corner of the free screen
    };

    struct SPlaces {
        std::vector<SPlace> all; // the last one is the newest

        void keep(SPlace place) {
            if (place.app.empty() || place.app.find_first_of("\t\n") != std::string::npos || place.box.w < 1 || place.box.h < 1)
                return;
            std::erase_if(all, [&](const auto& each) { return each.app == place.app && each.askW == place.askW && each.askH == place.askH; });
            all.push_back(std::move(place));
            if (all.size() > PLACES_KEPT)
                all.erase(all.begin(), all.begin() + static_cast<long>(all.size() - PLACES_KEPT));
        }
        const SPlace* same(const std::string& app, int w, int h) const {
            const auto IT = std::find_if(all.rbegin(), all.rend(), [&](const auto& each) { return each.app == app && each.askW == w && each.askH == h; });
            return IT == all.rend() ? nullptr : &*IT;
        }
        const SPlace* last(const std::string& app) const {
            const auto IT = std::find_if(all.rbegin(), all.rend(), [&](const auto& each) { return each.app == app; });
            return IT == all.rend() ? nullptr : &*IT;
        }

        std::string text() const {
            std::ostringstream out;
            for (const auto& each : all)
                out << each.app << '\t' << each.askW << ' ' << each.askH << ' ' << std::lround(each.box.x) << ' ' << std::lround(each.box.y) << ' ' << std::lround(each.box.w) << ' ' << std::lround(each.box.h) << '\n';
            return out.str();
        }
        void read(const std::string& text) { // a line that is broken is left out
            std::istringstream in(text);
            for (std::string line; std::getline(in, line);) {
                const auto TAB = line.find('\t');
                if (TAB == std::string::npos)
                    continue;
                SPlace             place{.app = line.substr(0, TAB)};
                std::istringstream numbers(line.substr(TAB + 1));
                if (numbers >> place.askW >> place.askH >> place.box.x >> place.box.y >> place.box.w >> place.box.h)
                    keep(std::move(place));
            }
        }
    };

    // An app that asks for the least it can be, or for less than that, has no wish at all. Firefox asks for 200 x 200 and can be no
    // smaller than 500 x 120: it takes every window for maximized here, because it is told so, and never notes a size.
    // 200 x 200 is also what GTK and Mozilla ask for when nobody has said anything: Thunderbird on a small screen, which hopes to be maximized.
    inline bool noWish(double w, double h, double leastW, double leastH) {
        if (w == 200 && h == 200)
            return true;
        return leastW > 1 && leastH > 1 && (w < leastW - 1 || h < leastH - 1 || (w <= leastW + 1 && h <= leastH + 1));
    }
    inline SArea usual(const SArea& free) {
        return {0, 0, std::round(std::min(free.w * 0.78, 1280.0)), std::round(free.h * 0.86)};
    }

    inline bool meet(const SArea& a, const SArea& b) {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }

    // `whole` is the new window with its bar and room where it would like to be, `others` are the windows on this desktop, whole too.
    // `known`: this is where it was, or beside its own sister; otherwise it may go where nothing is hidden.
    inline SArea openAt(SArea whole, const std::vector<SArea>& others, const SArea& free, bool known) {
        const double X0 = free.x + PART_GAP, Y0 = free.y + PART_GAP;
        const double FREE_X = std::max(0.0, free.x + free.w - PART_GAP - whole.w - X0), FREE_Y = std::max(0.0, free.y + free.h - PART_GAP - whole.h - Y0);
        whole.x = std::clamp(whole.x, X0, X0 + FREE_X);
        whole.y = std::clamp(whole.y, Y0, Y0 + FREE_Y);

        const auto hides = [&](const SArea& at) {
            return std::ranges::any_of(others, [&](const auto& each) { return std::abs(each.x - at.x) < PLACE_SAME && std::abs(each.y - at.y) < PLACE_SAME; });
        };
        const auto covers = [&](const SArea& at) { return std::ranges::any_of(others, [&](const auto& each) { return meet(at, each); }); };

        if (!known && covers(whole)) {
            std::vector<double> xs{whole.x, X0, X0 + FREE_X}, ys{whole.y, Y0, Y0 + FREE_Y};
            for (const auto& each : others) {
                xs.insert(xs.end(), {each.x + each.w + PART_GAP, each.x - PART_GAP - whole.w});
                ys.insert(ys.end(), {each.y + each.h + PART_GAP, each.y - PART_GAP - whole.h});
            }
            std::optional<SArea> best;
            double               least = 0;
            for (const double X : xs) {
                for (const double Y : ys) {
                    const SArea AT = {X, Y, whole.w, whole.h};
                    if (X < X0 - 0.01 || X > X0 + FREE_X + 0.01 || Y < Y0 - 0.01 || Y > Y0 + FREE_Y + 0.01 || covers(AT))
                        continue;
                    if (const double FAR = std::hypot(X - whole.x, Y - whole.y); !best || FAR < least) {
                        best  = AT;
                        least = FAR;
                    }
                }
            }
            if (best)
                return *best;
        }

        // One step to the right and down for each window that lies there. At the end of the screen it begins again at the other side.
        const SArea FIRST = whole;
        const auto  wrap  = [](double at, double length) { return length < PLACE_SAME ? 0 : std::fmod(at, length + 1); };
        for (int i = 1; i <= 60 && hides(whole); ++i) {
            whole.x = X0 + wrap(FIRST.x - X0 + i * PLACE_STEP, FREE_X);
            whole.y = Y0 + wrap(FIRST.y - Y0 + i * PLACE_STEP, FREE_Y);
        }
        return hides(whole) ? FIRST : whole;
    }

    // A window that grows or shrinks by a shortcut does so around its middle. An edge that lies at the end of the free screen stays
    // there, and one that grows does not leave the screen.
    inline void grow(double& at, double& length, double by, double from, double room) {
        const double FIRST = from + PART_GAP, LAST = from + room - PART_GAP, END = at + length;
        const bool   INSIDE = at >= FIRST - 1 && END <= LAST + 1, NEAR = std::abs(at - FIRST) <= 1, FAR = std::abs(END - LAST) <= 1;
        length = std::max(1.0, length + by);
        at     = NEAR ? at : FAR ? END - length : at - by / 2;
        if (by > 0 && INSIDE) {
            length = std::min(length, LAST - FIRST);
            at     = std::clamp(at, FIRST, LAST - length);
        }
    }
    inline SArea grown(SArea whole, double w, double h, const SArea& free) {
        grow(whole.x, whole.w, w, free.x, free.w);
        grow(whole.y, whole.h, h, free.y, free.h);
        return whole;
    }

    // ---- windows that share a gap ----------------------------------------------------
    // Windows that fill parts of the screen beside each other share the gap between them: who moves one side of it moves the other,
    // and with it every window that ends at the same line. The edges of a window: left, top, right, bottom.
    using SEdges = std::array<double, 4>;
    inline SEdges edgesOf(const SArea& a) {
        return {a.x, a.y, a.x + a.w, a.y + a.h};
    }
    inline SArea areaOfEdges(const SEdges& e) {
        return {e[0], e[1], e[2] - e[0], e[3] - e[1]};
    }

    struct SNeighbour {
        SEdges                was{};
        double                leastW = 0, leastH = 0;
        std::array<int, 4>    with = {-1, -1, -1, -1}; // each of its edges: with which edge of the window in the hand it goes
        bool                  goes() const {
            return std::ranges::any_of(with, [](int edge) { return edge >= 0; });
        }
    };

    constexpr double NEIGHBOUR_NEAR = 6; // a terminal rounds its size to whole letters

    inline void link(const SEdges& window, std::vector<SNeighbour>& others) {
        for (int edge = 0; edge < 4; ++edge) {
            const int    OTHER = (edge + 2) % 4, SIDE = (edge + 1) % 2, FAR = SIDE + 2; // the edge across the gap, and the span along it
            const double LINE = window[edge], ACROSS = LINE + (edge < 2 ? -PART_GAP : PART_GAP);
            const auto   near = [](double a, double b) { return std::abs(a - b) <= NEIGHBOUR_NEAR; };
            if (std::ranges::none_of(others, [&](const auto& each) { return near(each.was[OTHER], ACROSS) && each.was[SIDE] < window[FAR] && window[SIDE] < each.was[FAR]; }))
                continue; // the edge of the screen, or nobody there
            for (auto& each : others) {
                if (near(each.was[OTHER], ACROSS))
                    each.with[OTHER] = edge;
                else if (near(each.was[edge], LINE))
                    each.with[edge] = edge;
            }
        }
    }

    // The window in the hand goes from `was` to `now`, but no further than its neighbours can follow. Where they go then: moved().
    inline SEdges stretched(const SEdges& was, SEdges now, const std::vector<SNeighbour>& others) {
        for (int edge = 0; edge < 4; ++edge) {
            double low = -INFINITY, high = INFINITY;
            for (const auto& each : others) {
                for (int own = 0; own < 4; ++own) {
                    if (each.with[own] != edge)
                        continue;
                    const double ROOM = std::max(0.0, own % 2 == 0 ? each.was[2] - each.was[0] - each.leastW : each.was[3] - each.was[1] - each.leastH);
                    own < 2 ? high = std::min(high, ROOM) : low = std::max(low, -ROOM);
                }
            }
            now[edge] = was[edge] + std::clamp(now[edge] - was[edge], low, high);
        }
        return now;
    }
    inline SEdges moved(const SNeighbour& other, const SEdges& was, const SEdges& now) {
        SEdges to = other.was;
        for (int own = 0; own < 4; ++own) {
            if (other.with[own] >= 0)
                to[own] += now[other.with[own]] - was[other.with[own]];
        }
        return to;
    }
}
