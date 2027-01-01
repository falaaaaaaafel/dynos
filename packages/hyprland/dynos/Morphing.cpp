#include "Morphing.hpp"
#include "Corner.hpp"
#include "Glass.hpp"
#include "Throw.hpp"

#include "../config/ConfigValue.hpp"
#include "../config/shared/animation/AnimationTree.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../protocols/BackgroundEffect.hpp"
#include "../protocols/core/Compositor.hpp"

using namespace Dynos;

static constexpr double FAR = 80; // a menu that is further than this from the pointer was not opened with it: it comes out of its nearest edge. So does every submenu, or it would cover the row under the pointer

// ---- one moment ------------------------------------------------------------------------
CBox SMorphed::laid(const CBox& box) const {
    return {shape.middle() + (box.pos() - full.middle()) * part, box.size() * part};
}

CBox SMorphed::pixels(const CBox& box, double scale) {
    const double X = std::round(box.x * scale), Y = std::round(box.y * scale);
    return {X, Y, std::round((box.x + box.w) * scale) - X, std::round((box.y + box.h) * scale) - Y};
}

// ---- the way ---------------------------------------------------------------------------
static SP<Hyprutils::Animation::SAnimationPropertyConfig> evenly(double seconds) {
    auto pace             = makeShared<Hyprutils::Animation::SAnimationPropertyConfig>();
    pace->overridden      = true;
    pace->internalBezier  = "linear";
    pace->internalSpeed   = seconds * 10;
    pace->internalEnabled = 1;
    pace->pValues         = pace;
    return pace;
}

std::optional<CMorph> CMorph::born(SP<CWLSurfaceResource> surface, const Vector2D& at, const Vector2D& pointer, bool ofMenu, const std::string& paneOf, bool glassStays) {
    static auto PENABLED = CConfigValue<Config::INTEGER>("animations:enabled");
    const auto  USUAL    = Config::animationTree()->getAnimationPropertyConfig("fadePopupsIn");
    if (!*PENABLED || !USUAL || !USUAL->pValues || !USUAL->pValues->internalEnabled || !surface)
        return std::nullopt;
    if (!Desktop::View::CWLSurface::fromResource(surface) || PROTO::backgroundEffect->hasRegion(surface))
        return std::nullopt; // it says itself where its glass is: the desktop moves its own. GTK 4 asks for glass everywhere and tells no place

    CMorph morph;
    morph.measure(surface);
    if (morph.m_full.w < 4 || morph.m_full.h < 4)
        return std::nullopt;
    const CBox MENU = morph.m_full.copy().translate(at);
    const auto NEAR = Vector2D{std::clamp(pointer.x, MENU.x, MENU.x + MENU.w), std::clamp(pointer.y, MENU.y, MENU.y + MENU.h)};
    morph.m_from       = (ofMenu || pointer.distance(NEAR) > FAR ? NEAR : pointer) - MENU.pos();
    morph.m_paneOf     = paneOf;
    morph.m_glassStays = glassStays;
    morph.m_way        = Morph::opening(world(), MENU.w, MENU.h);
    morph.m_lasts      = morph.m_way.lasts();
    morph.m_pace       = evenly(morph.m_lasts);
    return morph;
}

CMorph CMorph::back(double t) const {
    auto now  = *this;
    now.m_way = Morph::closing(world(), m_full.w, m_full.h, m_way.at(std::clamp(t, 0.0, 1.0) * m_lasts));
    now.m_lasts = now.m_way.lasts();
    now.m_pace  = evenly(now.m_lasts);
    return now;
}

SP<Hyprutils::Animation::SAnimationPropertyConfig> CMorph::pace() const {
    return m_pace;
}

void CMorph::measure(SP<CWLSurfaceResource> surface) {
    const auto PANEL = surface ? panelIn(glassRegion(surface)) : std::nullopt;
    if (!PANEL)
        return;
    m_full           = PANEL->box;
    m_corner         = PANEL->radius;
    const CBox ALL   = surface->extends();
    m_around         = std::max({m_full.x - ALL.x, m_full.y - ALL.y, ALL.x + ALL.w - m_full.x - m_full.w, ALL.y + ALL.h - m_full.y - m_full.h, 0.0});
}

SMorphed CMorph::at(double t, const Vector2D& surface) const {
    const double P     = std::clamp(m_way.at(std::clamp(t, 0.0, 1.0) * m_lasts).x, 0.0, 1.0);
    const auto   SHAPE = Morph::at(P, m_full.w, m_full.h, m_corner, m_from.x, m_from.y);
    const auto   LAST  = Morph::smooth((P - Morph::WHOLE) / (1 - Morph::WHOLE));

    SMorphed     now;
    now.full   = m_full.copy().translate(surface);
    now.shape  = CBox{SHAPE.x, SHAPE.y, SHAPE.width, SHAPE.height}.translate(now.full.pos());
    now.radius = SHAPE.radius;
    now.power  = cornerPower(SHAPE.radius, std::min(SHAPE.width, SHAPE.height));
    // A menu may have a shadow and other corners than ours. They come out from below the glass at last, until nothing of them is cut off: the
    // corner of a box of the radius r takes r·(2^(1/n) - 1) off along each side, seen from where the curve crosses the diagonal.
    const double DEEP = std::pow(2, 1 / SMOOTHEST), ROOM = LAST * (m_corner * (DEEP - 1) + m_around * DEEP + 1);
    now.clip          = now.shape.copy().expand(ROOM);
    now.clipRadius    = now.radius + ROOM;
    now.part          = Morph::part(SHAPE, m_full.w, m_full.h, m_corner);
    now.ink           = Morph::ink(P);
    now.glass         = Morph::glass(P) * (m_glassStays ? 1 : 1 - LAST); // what covers it is there by then
    now.paneOf        = m_paneOf;
    return now;
}
