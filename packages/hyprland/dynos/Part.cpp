#include "Part.hpp"
#include "Glass.hpp"
#include "Room.hpp"
#include "Throw.hpp"

#include "../animation/AnimationManager.hpp"
#include "../config/ConfigValue.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowPresentation.hpp"
#include "../layout/LayoutManager.hpp"
#include "../layout/supplementary/DragController.hpp"
#include "../layout/target/WindowTarget.hpp"
#include "../managers/eventLoop/EventLoopManager.hpp"
#include "../managers/eventLoop/EventLoopTimer.hpp"
#include "../managers/fullscreen/FullscreenController.hpp"
#include "../output/Monitor.hpp"
#include "../render/Renderer.hpp"
#include "../render/pass/RectPassElement.hpp"
#include "../state/MonitorState.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <vector>

using namespace Dynos;
using Clock = std::chrono::steady_clock;

namespace {
    struct SPlaced {
        PHLWINDOWREF window;
        SArea        part;
        CBox         before, now;
    };
    std::vector<SPlaced> g_placed;
    bool                 g_edges = true;

    // The window in the hand, and what the pointer asks for.
    struct SCarried {
        PHLWINDOWREF         window;
        std::optional<SArea> part;
        bool                 meant = false; // long enough
    } g_carried;
    SP<CEventLoopTimer> g_dwell;

    // The pane: its four sides are on springs, and so is how much of it there is.
    struct SPane {
        PHLWINDOWREF                  window;
        PHLMONITORREF                 monitor;
        std::array<Newton::SState, 5> from; // left, top, right, bottom, light: from the goal
        std::array<double, 5>         goal = {};
        Newton::SSpring               spring;
        Clock::time_point             start;
        CBox                          drawn; // the last one
        bool                          there = false;
    } g_pane;
    constexpr double PANE_LIGHT = 1000, DONE = 0.4; // so many pixels as light: one spring and one end for all of it

    CBox             toBox(const SArea& a) {
        return {a.x, a.y, a.w, a.h};
    }
    SArea toArea(const CBox& b) {
        return {b.x, b.y, b.w, b.h};
    }

    bool mayGo(PHLWINDOW window) {
        return validMapped(window) && window->m_monitor && window->m_workspace && window->windowTarget() && !window->backend().traits().overrideRedirect;
    }

    SPlaced* placed(PHLWINDOW window) {
        std::erase_if(g_placed, [](const auto& each) { return !validMapped(each.window.lock()); });
        for (auto& each : g_placed) {
            if (each.window.lock() != window)
                continue;
            // Somebody has moved it or changed its size since: it is in no part any more.
            const CBox NOW = window->windowTarget()->position();
            // A terminal may round its size to whole letters by itself.
            if (NOW.pos().distance(each.now.pos()) < 2 && NOW.size().distance(each.now.size()) < 24)
                return &each;
            std::erase_if(g_placed, [&](const auto& other) { return other.window.lock() == window; });
            return nullptr;
        }
        return nullptr;
    }

    void put(PHLWINDOW window, const CBox& box) {
        stopSlide(window);
        g_pHyprRenderer->damageWindow(window);
        g_layoutManager->setTargetGeom(box, window->windowTarget()); // on its spring
        g_pHyprRenderer->damageWindow(window);
    }

    // The box of the app itself in that part: its bar and its room lie around it.
    CBox boxIn(PHLWINDOW window, const SArea& part) {
        const auto  FREE   = window->m_monitor->logicalBoxMinusReserved();
        const auto  AROUND = window->getWindowExtentsUnified(Desktop::View::RESERVED_EXTENTS);
        const auto  TARGET = window->windowTarget();
        const auto  LEAST  = TARGET->minSize().value_or(Vector2D{MIN_WINDOW_SIZE, MIN_WINDOW_SIZE});
        const auto  MOST   = TARGET->maxSize().value_or(Vector2D{INFINITY, INFINITY});
        const SArea AREA   = areaOf(part, toArea(FREE));
        double      x = AREA.x + AROUND.topLeft.x, y = AREA.y + AROUND.topLeft.y;
        double      w = AREA.w - AROUND.topLeft.x - AROUND.bottomRight.x, h = AREA.h - AROUND.topLeft.y - AROUND.bottomRight.y;
        settle(x, w, LEAST.x, MOST.x > 0 ? MOST.x : INFINITY, FREE.x + PART_GAP + AROUND.topLeft.x, FREE.x + FREE.w - PART_GAP - AROUND.bottomRight.x);
        settle(y, h, LEAST.y, MOST.y > 0 ? MOST.y : INFINITY, FREE.y + PART_GAP + AROUND.topLeft.y, FREE.y + FREE.h - PART_GAP - AROUND.bottomRight.y);
        return CBox{x, y, w, h}.round();
    }

    // ---- the pane ------------------------------------------------------------------
    std::array<double, 5> paneNow(bool* resting = nullptr) {
        const double          T = std::chrono::duration<double>(Clock::now() - g_pane.start).count();
        std::array<double, 5> all;
        bool                  still = true;
        for (size_t i = 0; i < all.size(); ++i) {
            const auto NOW = g_pane.spring.at(g_pane.from[i], T);
            still          = still && std::abs(NOW.x) < DONE && std::abs(NOW.v) < 12;
            all[i]         = g_pane.goal[i] + NOW.x;
        }
        if (resting)
            *resting = still;
        return all;
    }

    CBox boxOfPane(const std::array<double, 5>& sides) {
        return {sides[0], sides[1], std::max(1.0, sides[2] - sides[0]), std::max(1.0, sides[3] - sides[1])};
    }

    void wake() {
        if (const auto MONITOR = g_pane.monitor.lock(); MONITOR)
            MONITOR->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
        if (Animation::mgr())
            Animation::mgr()->requestTick();
    }

    void sendPane(PHLWINDOW window, const CBox& to, bool stays) {
        static auto           ON = CConfigValue<Config::INTEGER>("animations:enabled");
        const auto            WHOLE = wholeOf(window);
        const double          T     = std::chrono::duration<double>(Clock::now() - g_pane.start).count();
        const auto            WAS   = g_pane.there ? paneNow() : std::array<double, 5>{WHOLE.x, WHOLE.y, WHOLE.x + WHOLE.w, WHOLE.y + WHOLE.h, 0};
        std::array<double, 5> speed = {};
        for (size_t i = 0; g_pane.there && i < speed.size(); ++i)
            speed[i] = g_pane.spring.at(g_pane.from[i], T).v; // it turns around without a jolt
        g_pane.window  = window;
        g_pane.monitor = window->m_monitor;
        g_pane.goal    = {to.x, to.y, to.x + to.w, to.y + to.h, stays ? PANE_LIGHT : 0};
        g_pane.spring  = Newton::springOf(world(), std::sqrt(std::max(1.0, to.w * to.h)), Newton::GLASS);
        g_pane.start   = Clock::now();
        for (size_t i = 0; i < WAS.size(); ++i)
            g_pane.from[i] = *ON ? Newton::SState{WAS[i] - g_pane.goal[i], speed[i]} : Newton::SState{};
        g_pane.there = true;
        wake();
    }

    bool inHand(PHLWINDOW window) {
        const auto HELD = g_layoutManager->dragController()->target();
        return HELD && window && HELD->window() == window;
    }

    void showPart() {
        const auto WINDOW = g_carried.window.lock();
        if (!g_carried.part || !mayGo(WINDOW) || !inHand(WINDOW))
            return;
        g_carried.meant = true;
        sendPane(WINDOW, toBox(areaOf(*g_carried.part, toArea(WINDOW->m_monitor->logicalBoxMinusReserved()))), true);
    }

    void hidePart(bool intoWindow) {
        g_carried.meant = false;
        const auto WINDOW = g_pane.window.lock();
        if (!g_pane.there)
            return;
        if (validMapped(WINDOW))
            sendPane(WINDOW, intoWindow ? wholeOf(WINDOW) : boxOfPane(g_pane.goal), false);
        else {
            g_pHyprRenderer->damageBox(g_pane.drawn);
            g_pane = {};
        }
    }

    void ask(std::optional<double> seconds) {
        if (!g_dwell) {
            g_dwell = makeShared<CEventLoopTimer>(std::nullopt, [](SP<CEventLoopTimer>, void*) { showPart(); }, nullptr);
            g_pEventLoopManager->addTimer(g_dwell);
        }
        g_dwell->updateTimeout(seconds ? std::optional{std::chrono::milliseconds(std::lround(*seconds * 1000))} : std::nullopt);
    }
}

// ---- into a part and back --------------------------------------------------------
void Dynos::place(PHLWINDOW window, const SArea& part) {
    if (!mayGo(window) || part.w <= 0 || part.h <= 0)
        return;
    if (Fullscreen::controller()->isFullscreen(window))
        Fullscreen::controller()->setFullscreenMode(window, Fullscreen::FSMODE_NONE);
    if (!window->isFloating())
        g_layoutManager->changeFloatingMode(window->windowTarget());
    const auto* WAS    = placed(window);
    const CBox  BEFORE = WAS ? WAS->before : window->windowTarget()->position();
    put(window, boxIn(window, part));
    std::erase_if(g_placed, [&](const auto& each) { return each.window.lock() == window; });
    g_placed.push_back({.window = window, .part = part, .before = BEFORE, .now = window->windowTarget()->position()});
}

bool Dynos::placeBack(PHLWINDOW window) {
    const auto* WAS = mayGo(window) ? placed(window) : nullptr;
    if (!WAS)
        return false;
    const CBox BEFORE = WAS->before;
    std::erase_if(g_placed, [&](const auto& each) { return each.window.lock() == window; });
    put(window, BEFORE);
    return true;
}

void Dynos::zoom(PHLWINDOW window) {
    const auto* WAS = mayGo(window) ? placed(window) : nullptr;
    if (!WAS || WAS->part != PART_ALL || !placeBack(window))
        place(window, PART_ALL);
}

void Dynos::zoomLater(PHLWINDOW window) {
    g_pEventLoopManager->doLater([ref = PHLWINDOWREF{window}] {
        if (const auto WINDOW = ref.lock(); WINDOW)
            zoom(WINDOW);
    });
}

void Dynos::edges(bool on) {
    g_edges = on;
}

// ---- in the hand -----------------------------------------------------------------
std::optional<CBox> Dynos::takenFromPart(PHLWINDOW window, const Vector2D& pointer) {
    const auto* WAS = mayGo(window) ? placed(window) : nullptr;
    if (!WAS)
        return std::nullopt;
    const auto AWAY = carriedAway(pointer.x, pointer.y, toArea(WAS->now), WAS->before.w, WAS->before.h);
    std::erase_if(g_placed, [&](const auto& each) { return each.window.lock() == window; });
    return toBox(AWAY);
}

void Dynos::follow(SP<Layout::ITarget> target) {
    const auto WINDOW = target->window();
    if (WINDOW && WINDOW->sizeAnimation()->isBeingAnimated()) {
        WINDOW->positionAnimation()->warp();
        WINDOW->presentation().updateDecorations();
    } else
        target->warpPositionSize();
}

void Dynos::carried(PHLWINDOW window, const Vector2D& pointer) {
    if (!mayGo(window) || !window->isFloating() || Fullscreen::controller()->isFullscreen(window))
        return;
    // The screen below the pointer, which may be another one than that of most of the window.
    const auto MONITOR = State::monitorState()->query().vec(pointer).run();
    const auto PART    = g_edges && MONITOR && MONITOR == window->m_monitor ? partAt(pointer.x, pointer.y, toArea(MONITOR->logicalBox())) : std::nullopt;
    if (g_carried.window.lock() == window && g_carried.part == PART)
        return;
    const bool SHOWN = g_carried.window.lock() == window && g_carried.meant;
    g_carried        = {.window = window, .part = PART, .meant = false};
    if (!PART) {
        ask(std::nullopt);
        hidePart(true);
    } else if (SHOWN)
        showPart(); // from one part to the next without waiting again
    else
        ask(PART_DWELL);
}

bool Dynos::putDown(PHLWINDOW window) {
    const auto WHAT = g_carried;
    const bool GOES = WHAT.meant && WHAT.part && window && WHAT.window.lock() == window;
    g_carried       = {};
    ask(std::nullopt);
    hidePart(!GOES);
    if (GOES)
        place(window, *WHAT.part);
    return GOES;
}

// ---- drawing ---------------------------------------------------------------------
void Dynos::tickPart() {
    if (!g_pane.there)
        return;
    if (g_carried.meant && !inHand(g_carried.window.lock())) { // it was taken out of the hand, and nobody put it down
        g_carried = {};
        hidePart(true);
    }
    bool       resting = false;
    const auto SIDES   = paneNow(&resting);
    const bool GONE    = !validMapped(g_pane.window.lock()) || (resting && g_pane.goal[4] == 0);
    const auto NOW     = boxOfPane(SIDES);
    if (!resting || GONE || NOW != g_pane.drawn) {
        g_pHyprRenderer->damageBox(g_pane.drawn.copy().expand(GLASS_REACH));
        g_pHyprRenderer->damageBox(NOW.copy().expand(GLASS_REACH));
    }
    g_pane.drawn = NOW;
    if (GONE)
        g_pane = {};
    else if (!resting)
        wake();
}

void Dynos::drawPart(Render::CRenderContext& ctx, PHLWINDOW window, PHLMONITOR monitor) {
    if (!g_pane.there || g_pane.window.lock() != window || g_pane.monitor.lock() != monitor)
        return;
    const auto  SIDES = paneNow();
    const float LIGHT = std::clamp(SIDES[4] / PANE_LIGHT, 0.0, 1.0);
    if (LIGHT < 0.01F)
        return;
    CRectPassElement::SRectData data;
    data.box           = boxOfPane(SIDES).translate(-monitor->m_position).scale(monitor->m_scale).round();
    data.color         = CHyprColor(1, 1, 1, 0.10F * LIGHT);
    data.round         = std::lround(window->presentation().rounding() * monitor->m_scale);
    data.roundingPower = window->presentation().roundingPower();
    data.blur          = true;
    data.blurA         = LIGHT;
    data.blurOwner     = window;
    glassBelongsTo("window");
    g_pHyprRenderer->addPassElement(ctx, makeUnique<CRectPassElement>(data));
}

void Dynos::stopParts() {
    if (g_dwell && g_pEventLoopManager)
        g_pEventLoopManager->removeTimer(g_dwell);
    g_dwell.reset();
    g_placed.clear();
    g_carried = {};
    g_pane    = {};
}
