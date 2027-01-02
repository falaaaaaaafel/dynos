#include "Overview.hpp"
#include "OverviewLaw.hpp"
#include "Panes.hpp"
#include "Room.hpp"

#include "../desktop/state/LayerState.hpp"
#include "../desktop/view/LayerSurface.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../animation/AnimationManager.hpp"
#include "../output/Monitor.hpp"
#include "../protocols/LayerShell.hpp"
#include "../protocols/core/Compositor.hpp"
#include "../render/Renderer.hpp"
#include "../render/pass/TexPassElement.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Dynos;
using namespace Render;

// ---- the overview --------------------------------------------------------------------
namespace {
    struct SEnd {
        PHLMONITORREF       monitor;
        SP<IFramebuffer>    picture;
        Time::steady_tp     since;
        bool                seen = false, done = false;
    };
    std::vector<SEnd>         g_ends;
    std::vector<PHLWINDOWREF> g_asked;
    const CPortrait*          g_portrait = nullptr;
    struct {
        PHLMONITORREF    monitor;
        SP<IFramebuffer> picture;
    } g_behind;
}

bool Dynos::isOverview(PHLLS layer) {
    return layer && layer->m_namespace == "dynos-mission";
}

PHLLS Dynos::overviewOn(PHLMONITOR monitor) {
    if (!monitor)
        return nullptr;
    for (const auto& ref : monitor->m_layerSurfaceLayers[ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY])
        if (const auto LAYER = ref.lock(); isOverview(LAYER) && LAYER->mapped())
            return LAYER;
    return nullptr;
}

static void look(const SEnd& end) { // the picture changes, and nothing behind it
    const auto MONITOR = end.monitor.lock();
    if (!MONITOR)
        return;
    const CCause CAUSE(end.picture->getTexture());
    g_pHyprRenderer->damageMonitor(MONITOR);
}

void Dynos::overviewEnds(PHLLS panel) {
    const auto MONITOR = panel ? panel->m_monitor.lock() : nullptr;
    if (!MONITOR || overviewOn(MONITOR) != panel)
        return;
    std::erase_if(g_ends, [&](const auto& end) { return !end.monitor || end.monitor == MONITOR; });
    if (const auto PICTURE = g_pHyprRenderer->makeSceneFB(MONITOR, panel); PICTURE && PICTURE->getTexture())
        g_ends.push_back({.monitor = MONITOR, .picture = PICTURE});
    g_pHyprRenderer->damageMonitor(MONITOR); // the windows are back
    if (Animation::mgr())
        Animation::mgr()->requestTick();
}

bool Dynos::overviewGoes(PHLMONITOR monitor) {
    return std::ranges::any_of(g_ends, [&](const auto& end) { return end.monitor == monitor; });
}

void Dynos::drawOverviewEnd(CRenderContext& ctx, PHLMONITOR monitor) {
    const auto END = std::ranges::find_if(g_ends, [&](const auto& end) { return end.monitor == monitor; });
    if (END == g_ends.end())
        return;
    const auto NOW = Time::steadyNow();
    if (!END->seen)
        END->since = NOW;
    END->seen           = true;
    const double PASSED = std::chrono::duration<double>(NOW - END->since).count();
    END->done           = PASSED >= COverviewLaw::SECONDS;
    // Also the last frame has it, with nothing of it to be seen: the glass below knows by its name that only this picture has changed.
    CTexPassElement::SRenderData data;
    data.tex = END->picture->getTexture();
    data.box = {{}, monitor->m_transformedSize};
    data.a   = COverviewLaw::there(PASSED);
    IHyprRenderer::addPassElement(ctx, makeUnique<CTexPassElement>(std::move(data)));
}

void Dynos::tickOverview() {
    if (g_ends.empty())
        return;
    std::erase_if(g_ends, [](const auto& end) { return end.done || !end.monitor; });
    for (const auto& end : g_ends)
        look(end);
    if (!g_ends.empty() && Animation::mgr())
        Animation::mgr()->requestTick();
}

void Dynos::stopOverview() {
    g_ends.clear();
    g_asked.clear();
    g_behind = {};
}

// ---- portraits -----------------------------------------------------------------------
CPortrait::CPortrait(PHLMONITOR monitor, const Vector2D& at, SP<IFramebuffer> behind) :
    m_at(at), m_behind(std::move(behind)), m_monitor(monitor), m_before(monitor->m_position), m_outer(std::exchange(g_portrait, this)) {
    // All that is drawn is placed from the corner of the screen. So much less than a pixel that no place is rounded to another one.
    if (at != Vector2D{})
        monitor->m_position = m_before + at / monitor->m_scale - Vector2D{1e-7, 1e-7};
}

CPortrait::~CPortrait() {
    g_portrait = m_outer;
    if (const auto MONITOR = m_monitor.lock(); MONITOR && m_at != Vector2D{})
        MONITOR->m_position = m_before;
}

const CPortrait* CPortrait::now() {
    return g_portrait;
}

// The panels of the shell have names of their own; the island and whoever shares a screen do not.
bool Dynos::sitsForPortraits(wl_client* client) {
    return client && std::ranges::any_of(Desktop::layerState()->layers(), [&](const auto& layer) {
        const auto SURFACE = layer && layer->m_namespace.starts_with("dynos-") && layer->wlSurface() ? layer->wlSurface()->resource() : nullptr;
        return SURFACE && SURFACE->client() == client;
    });
}

Vector2D Dynos::portraitSize(PHLWINDOW window) {
    const auto MONITOR = window->m_monitor.lock();
    return MONITOR ? COverviewLaw::size(wholeOf(window).size(), MONITOR->m_scale) : Vector2D{};
}

Vector2D Dynos::portraitFrom(PHLWINDOW window) {
    const auto MONITOR = window->m_monitor.lock();
    return MONITOR ? COverviewLaw::from(wholeOf(window).pos() - MONITOR->m_position, MONITOR->m_scale) : Vector2D{};
}

void Dynos::askPortrait(PHLWINDOW window) {
    if (!portraitAsked(window))
        g_asked.emplace_back(window);
}

bool Dynos::portraitAsked(PHLWINDOW window) {
    return window && std::ranges::contains(g_asked, PHLWINDOWREF{window});
}

void Dynos::portraitsTaken(PHLMONITOR monitor) {
    std::erase_if(g_asked, [&](const auto& ref) {
        const auto WINDOW = ref.lock();
        return !WINDOW || WINDOW->m_monitor == monitor;
    });
    if (g_behind.monitor == monitor)
        g_behind = {};
}

SP<IFramebuffer> Dynos::sceneBehind(PHLMONITOR monitor) {
    if (!g_behind.picture || g_behind.monitor != monitor)
        g_behind = {.monitor = monitor, .picture = g_pHyprRenderer->makeSceneFB(monitor)};
    return g_behind.picture;
}
