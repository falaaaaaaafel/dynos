#include "Places.hpp"
#include "Part.hpp"
#include "PlacesLaw.hpp"
#include "Room.hpp"

#include "../desktop/history/WindowHistoryTracker.hpp"
#include "../desktop/rule/windowRule/WindowRuleApplicator.hpp"
#include "../desktop/state/WindowState.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowMetadata.hpp"
#include "../event/EventBus.hpp"
#include "../layout/target/WindowTarget.hpp"
#include "../managers/fullscreen/FullscreenController.hpp"
#include "../output/Monitor.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ranges>
#include <sstream>

using namespace Dynos;

namespace {
    struct SAsked {
        PHLWINDOWREF window;
        Vector2D     size;
    };
    SPlaces                          g_places;
    std::vector<SAsked>              g_asked;
    std::vector<CHyprSignalListener> g_listeners;
    bool                             g_ready = false;

    std::filesystem::path            file() {
        const char *STATE = getenv("XDG_STATE_HOME"), *HOME = getenv("HOME");
        return std::filesystem::path(STATE && *STATE ? STATE : std::string(HOME ? HOME : "") + "/.local/state") / "dynos/places";
    }

    SArea toArea(const CBox& b) {
        return {b.x, b.y, b.w, b.h};
    }

    bool fixed(PHLWINDOW window) {
        const auto LEAST = window->layoutTarget()->minSize(), MOST = window->layoutTarget()->maxSize();
        return LEAST && MOST && MOST->x > 0 && MOST->y > 0 && LEAST->x >= MOST->x - 1 && LEAST->y >= MOST->y - 1;
    }

    void closed(PHLWINDOW window) {
        const auto IT = std::ranges::find_if(g_asked, [&](const auto& each) { return each.window.lock() == window; });
        if (IT == g_asked.end())
            return;
        const Vector2D ASK = IT->size;
        g_asked.erase(IT);
        if (!window->isFloating() || !window->m_monitor || Fullscreen::controller()->isFullscreen(window) || (window->m_state & Desktop::View::WINDOW_STATE_PINNED))
            return;
        const auto FREE = window->m_monitor->logicalBoxMinusReserved();
        auto       box  = toArea(usualBox(window));
        box.x -= FREE.x;
        box.y -= FREE.y;
        g_places.keep({.app = window->metadata().appID(), .askW = static_cast<int>(std::lround(ASK.x)), .askH = static_cast<int>(std::lround(ASK.y)), .box = box});
        // Written beside it and put in its place: whatever happens meanwhile, there is a whole file.
        std::error_code none;
        const auto      AT = file(), NEW = std::filesystem::path(AT.string() + ".new");
        std::filesystem::create_directories(AT.parent_path(), none);
        if (std::ofstream out(NEW, std::ios::trunc); out << g_places.text() && out.flush())
            std::filesystem::rename(NEW, AT, none);
    }
}

std::optional<CBox> Dynos::opensAt(PHLWINDOW window, const CBox& asked, const CBox& free) {
    const auto& RULES = window->m_ruleApplicator->static_;
    if (!g_ready || window->backend().traits().overrideRedirect || window->backend().parent() || (window->m_state & Desktop::View::WINDOW_STATE_PINNED) || RULES.pin.value_or(false) || picture(window))
        return std::nullopt;
    const std::string APP = window->metadata().appID();
    std::erase_if(g_asked, [](const auto& each) { return !each.window; });
    if (!APP.empty())
        g_asked.push_back({.window = window, .size = asked.size()});
    if (RULES.position || RULES.size || RULES.center.value_or(false))
        return std::nullopt;

    const auto LEAST = window->layoutTarget()->minSize().value_or(Vector2D{});
    const auto OWN   = window->backend().geometry().box.size(); // before it was made to fit what it can be
    const auto WISH  = OWN.x > 2 && OWN.y > 2 ? OWN : asked.size();
    const int  W = std::lround(asked.w), H = std::lround(asked.h);
    CBox       box = asked;

    // A sister that is open counts more than what was noted when another one closed.
    std::vector<SArea> others;
    const SAsked*      sister = nullptr;
    for (const auto& each : Desktop::windowState()->windows()) {
        if (each == window || !validMapped(each) || each->m_workspace != window->m_workspace || each->isHidden() || (each->m_state & Desktop::View::WINDOW_STATE_PINNED) || each->backend().traits().overrideRedirect)
            continue;
        others.push_back(toArea(each->layoutTarget()->position()));
        const auto IT = std::ranges::find_if(g_asked, [&](const auto& other) { return other.window.lock() == each; });
        if (!APP.empty() && IT != g_asked.end() && each->metadata().appID() == APP)
            sister = &*IT; // the highest of them is the last one
    }
    const auto SISTER = sister ? sister->window.lock() : nullptr;
    const bool ALIKE  = SISTER && std::lround(sister->size.x) == W && std::lround(sister->size.y) == H;
    const auto SAME = g_places.same(APP, W, H), LAST = g_places.last(APP);
    const bool CHANGES = !fixed(window);

    if (CHANGES && ALIKE) {
        const auto BOX = usualBox(SISTER);
        box.w = BOX.w, box.h = BOX.h;
    } else if (CHANGES && SAME)
        box.w = SAME->box.w, box.h = SAME->box.h;
    else if (CHANGES && noWish(WISH.x, WISH.y, LEAST.x, LEAST.y)) {
        const auto USUAL = usual(toArea(free));
        box.w = std::max(USUAL.w, LEAST.x), box.h = std::max(USUAL.h, LEAST.y);
    }

    if (SISTER) {
        const auto BOX = usualBox(SISTER);
        box.x = BOX.x, box.y = BOX.y;
    } else if (LAST)
        box.x = free.x + LAST->box.x, box.y = free.y + LAST->box.y;
    else
        box.x = free.x + (free.w - box.w) / 2, box.y = free.y + (free.h - box.h) / 2;

    // Its bar and its room are not there yet; fit() (Room.cpp) brings in what they push over the edge.
    const auto AT = openAt(toArea(box), others, toArea(free), SISTER || LAST);
    return CBox{AT.x, AT.y, AT.w, AT.h}.round();
}

PHLWINDOW Dynos::usedBefore(PHLWORKSPACE desktop, PHLWINDOW gone) {
    if (!desktop)
        return nullptr;
    const auto ALL = Desktop::History::windowTracker()->historyForWorkspace(desktop);
    for (const auto& each : ALL | std::views::reverse) {
        if (const auto WINDOW = each.lock(); WINDOW != gone && validMapped(WINDOW) && !WINDOW->isHidden() && WINDOW->acceptsInput() && !WINDOW->backend().traits().overrideRedirect)
            return WINDOW;
    }
    return nullptr;
}

void Dynos::startPlaces() {
    std::ifstream     in(file());
    std::stringstream text;
    if (in)
        text << in.rdbuf();
    g_places.read(text.str());
    g_ready = true;
    g_listeners.push_back(Event::bus()->m_events.window.close.listen([](PHLWINDOW window) { closed(window); }));
}

void Dynos::stopPlaces() {
    g_ready = false;
    g_listeners.clear();
    g_asked.clear();
}
