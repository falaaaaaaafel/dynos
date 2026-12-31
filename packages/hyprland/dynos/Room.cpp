#include "titlebar-compat.hpp"
#include "Room.hpp"
#include "Corner.hpp"
#include "Dynos.hpp"

#include "../desktop/view/Subsurface.hpp"
#include "../layout/space/Space.hpp"
#include "../render/decorations/DecorationPositioner.hpp"

#include <algorithm>
#include <cmath>
#include <format>

using namespace Compat;
using namespace Dynos;

namespace {
    // Nobody cuts anything off a window that fills the screen, or off a menu of an old app. The apps of dynOS and the settings
    // of DynoShell know the corner and keep away from it themselves (shell/look/Corner.js).
    Room wanted(PHLWINDOW window, bool evenFull = false) {
        static auto ROUNDING = CConfigValue<Config::INTEGER>("decoration:rounding");
        static auto POWER    = CConfigValue<Config::FLOAT>("decoration:rounding_power");
        if (!valid(window) || window->backend().traits().overrideRedirect || (!evenFull && fullscreen(window)) || Dynos::picture(window) || !window->m_ruleApplicator->decorate().valueOrDefault() ||
            windowClass(window).starts_with("org.dynos.") || windowClass(window) == "org.quickshell")
            return {};
        const auto   SIZE   = window->sizeAnimation()->goal();
        const float  BENT   = window->m_ruleApplicator->roundingPower().valueOr(*POWER);
        const double AROUND = std::ceil(cornerRoom(cornerOf(window->m_ruleApplicator->rounding().valueOr(*ROUNDING), BENT, SIZE.x, SIZE.y), BENT) - 0.01);
        return {{AROUND, Titlebars::above(window) ? 0.0 : AROUND}, {AROUND, AROUND}}; // a bar is higher than the corner
    }

    class CRoom;
    std::vector<WP<CRoom>>           g_rooms;
    std::vector<CHyprSignalListener> g_listeners;

    class CRoom : public IHyprWindowDecoration {
      public:
        CRoom(PHLWINDOW window) : IHyprWindowDecoration(window), m_of(window) {}
        virtual ~CRoom() {
            std::erase_if(g_rooms, [this](const auto& other) { return other.expired() || other.get() == this; });
        }

        SDecorationPositioningInfo getPositioningInfo() override {
            m_room = wanted(m_of.lock());
            SDecorationPositioningInfo info;
            info.policy         = DECORATION_POSITION_STICKY;
            info.edges          = DECORATION_EDGE_TOP | DECORATION_EDGE_BOTTOM | DECORATION_EDGE_LEFT | DECORATION_EDGE_RIGHT;
            info.priority       = 10006; // nearer to the app than its bar (10005) and its border (10000)
            info.reserved       = true;
            info.desiredExtents = m_room;
            return info;
        }
        void            onPositioningReply(const SDecorationPositioningReply&) override {}
        // Drawn with the app itself (SurfacePassElement.cpp).
        void            draw(Render::CRenderContext&, PHLMONITOR, float const&, const Render::SWindowRenderPresentation&) override {}
        void            damageEntire() override {}
        eDecorationType getDecorationType() override {
            return DECORATION_CUSTOM;
        }
        eDecorationLayer getDecorationLayer() override {
            return DECORATION_LAYER_UNDER;
        }
        uint64_t getDecorationFlags() override {
            return DECORATION_PART_OF_MAIN_WINDOW;
        }
        std::string getDisplayName() override {
            return "dynOS room";
        }

        // Called for every move, size and rule. Placing decorations again in the middle of that would ask for itself.
        void updateWindow(PHLWINDOW window) override {
            if (m_asked || wanted(window) == m_room)
                return;
            m_asked = true;
            g_pEventLoopManager->doLater([self = m_self] {
                if (!self)
                    return;
                self->m_asked = false;
                self->again();
            });
        }

        void again() {
            const auto WINDOW = m_of.lock();
            if (!validMapped(WINDOW))
                return;
            tag();
            g_pHyprRenderer->damageWindow(WINDOW);
            g_pDecorationPositioner->repositionDeco(this);
            if (const auto TARGET = WINDOW->layoutTarget(); TARGET && !fullscreen(WINDOW))
                TARGET->recalc(); // one that fills its place gives the room from its own size
            g_pHyprRenderer->damageWindow(WINDOW);
        }

        // A tag says how wide the room is, for whoever places the window (Compositor.qml, and WindowShortcuts.js of DynoShell).
        // It stays while the window fills the screen: it is placed when it comes back from there.
        void tag() {
            const int         AROUND = std::lround(wanted(m_of.lock(), true).bottomRight.x);
            const std::string TAG    = AROUND > 0 ? std::format("dynos-room-{}", AROUND) : "";
            if (TAG == m_tag)
                return;
            auto& keeper = m_of->m_ruleApplicator->m_tagKeeper;
            if (!m_tag.empty())
                keeper.applyTag("-" + m_tag);
            if (!TAG.empty())
                keeper.applyTag("+" + TAG);
            m_tag = TAG;
        }

        WP<CRoom>    m_self;
        PHLWINDOWREF m_of;
        Room         m_room;

      private:
        bool        m_asked = false;
        std::string m_tag;
    };

    void give(PHLWINDOW window) {
        if (!validMapped(window) || std::ranges::any_of(g_rooms, [&](const auto& room) { return room && room->m_of == window; }))
            return;
        auto room    = makeShared<CRoom>(window);
        room->m_self = room;
        g_rooms.emplace_back(room);
        room->tag();
        window->presentation().addDecoration(std::move(room));
    }

    // An app may ask for more than the island and the Dock leave free, because it remembers a larger screen or does not know of
    // its bar and its room. Later the person moves it wherever they like; only its first place is ours.
    void fit(PHLWINDOW window) {
        if (!validMapped(window) || !floating(window) || fullscreen(window) || window->backend().traits().overrideRedirect || (window->m_state & Desktop::View::WINDOW_STATE_PINNED))
            return;
        const auto TARGET = window->layoutTarget();
        if (!TARGET || !TARGET->space())
            return;
        const CBox FREE   = TARGET->space()->workArea(true);
        const auto AROUND = window->getWindowExtentsUnified(Desktop::View::RESERVED_EXTENTS);
        CBox       whole  = TARGET->position();
        whole.addExtents(AROUND);
        const Span X = fitted({whole.x, whole.w}, {FREE.x, FREE.w}), Y = fitted({whole.y, whole.h}, {FREE.y, FREE.h});
        if (X.at == whole.x && Y.at == whole.y && X.length == whole.w && Y.length == whole.h)
            return;
        TARGET->setPositionGlobal(CBox{X.at, Y.at, X.length, Y.length}.addExtents(Room{-AROUND.topLeft, -AROUND.bottomRight}));
    }
}

void Dynos::grew(PHLWINDOW window) {
    const auto TARGET = validMapped(window) ? window->layoutTarget() : nullptr;
    if (!TARGET || !TARGET->space())
        return;
    const CBox FREE = TARGET->space()->workArea(true), APP = TARGET->position();
    if (APP.w > FREE.w || APP.h > FREE.h)
        g_pEventLoopManager->doLater([ref = PHLWINDOWREF{window}] { fit(ref.lock()); });
}

Room Dynos::roomOf(PHLWINDOW window) {
    for (const auto& room : g_rooms) {
        if (room && room->m_of == window)
            return room->m_room;
    }
    return {};
}

CBox Dynos::bodyOf(PHLWINDOW window) {
    CBox body = box(window);
    body.addExtents(roomOf(window));
    return body;
}

CBox Dynos::wholeOf(PHLWINDOW window) {
    return g_pDecorationPositioner->getBoxWithIncludedDecos(window);
}

std::optional<double> Dynos::menuOf(const Desktop::View::CWindow& window) {
    if (!window.backend().isX11() || !window.backend().traits().overrideRedirect)
        return std::nullopt;
    const auto VIEW = window.wlSurface();
    const auto SEEN = VIEW && VIEW->resource() ? VIEW->resource()->m_current.texture : nullptr;
    return SEEN && SEEN->m_opaque ? MENU : 0;
}

bool Dynos::picture(PHLWINDOW window) {
    return window->m_ruleApplicator->m_tagKeeper.isTagged("dynos-picture");
}

Vector2D Dynos::intoApp(PHLWINDOW window, const Vector2D& at) {
    const CBox APP = box(window);
    if (APP.w < 1 || APP.h < 1 || APP.containsPoint(at) || !bodyOf(window).containsPoint(at))
        return at;
    return {std::clamp(at.x, APP.x, APP.x + APP.w - 1), std::clamp(at.y, APP.y, APP.y + APP.h - 1)};
}

CRegion Dynos::withRoom(SP<CWLSurfaceResource> surface, CRegion damage) {
    const auto OURS   = Desktop::View::CWLSurface::fromResource(surface);
    const auto VIEW   = OURS ? OURS->view() : nullptr;
    const auto PART   = Desktop::View::CSubsurface::fromView(VIEW);
    const auto WINDOW = PART ? PART->window() : Desktop::View::CWindow::fromView(VIEW);
    if (!WINDOW)
        return damage;
    const Room ROOM = roomOf(WINDOW);
    if (ROOM == Room{})
        return damage;

    const CBox APP = box(WINDOW);
    CRegion    all = damage.copy();
    damage.forEachRect([&](const auto& rect) {
        // The colour of the room comes from this far beside it and this deep in the app (onward() in surface.frag).
        const double FAR = 3.4 * ROOM.bottomRight.x + 1, DEEP = 1.8 * ROOM.bottomRight.x + 1, X = rect.x1 - FAR, Y = rect.y1 - FAR, W = rect.x2 - rect.x1 + 2 * FAR, H = rect.y2 - rect.y1 + 2 * FAR;
        if (rect.x1 <= APP.x + DEEP && ROOM.topLeft.x > 0)
            all.add(CBox{APP.x - ROOM.topLeft.x - 1, Y, ROOM.topLeft.x + 2, H});
        if (rect.x2 >= APP.x + APP.w - DEEP && ROOM.bottomRight.x > 0)
            all.add(CBox{APP.x + APP.w - 1, Y, ROOM.bottomRight.x + 2, H});
        if (rect.y1 <= APP.y + DEEP && ROOM.topLeft.y > 0)
            all.add(CBox{X, APP.y - ROOM.topLeft.y - 1, W, ROOM.topLeft.y + 2});
        if (rect.y2 >= APP.y + APP.h - DEEP && ROOM.bottomRight.y > 0)
            all.add(CBox{X, APP.y + APP.h - 1, W, ROOM.bottomRight.y + 2});
    });
    return all;
}

void Dynos::startRoom() {
    g_listeners.push_back(Event::bus()->m_events.window.open.listen([](PHLWINDOW window) {
        give(window);
        g_pEventLoopManager->doLater([ref = PHLWINDOWREF{window}] { fit(ref.lock()); }); // when it has its bar too
    }));
    for (const auto& window : windows())
        give(window);
}

void Dynos::stopRoom() {
    g_listeners.clear();
}
