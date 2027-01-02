#include "Glass.hpp"
#include "Corner.hpp"
#include "Newton.hpp"
#include "Optics.hpp"
#include "Throw.hpp"

#include "../config/ConfigValue.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../output/Monitor.hpp"
#include "../protocols/XDGShell.hpp"
#include "../protocols/core/Compositor.hpp"
#include "../render/Renderer.hpp"
#include "../render/Shader.hpp"

#include <algorithm>
#include <cmath>
#include <map>

using namespace Dynos;

// The top row of a rounded box is shorter. Either it alone is, then it tells the radius; or the rows follow a circle,
// then it is r - sqrt(r^2 - (r - 1/2)^2) shorter at each end. Several boxes side by side share one shape: that of all.
std::optional<SPanel> Dynos::panelIn(const CRegion& region) {
    const auto ROWS = region.getRects();
    if (ROWS.empty())
        return std::nullopt;

    const auto   ALL   = region.copy().getExtents();
    const double INSET = ROWS[0].x1 - ALL.x;
    double       radius = 0;
    if (INSET > 0 && ROWS[0].x2 < ALL.x + ALL.w) {
        const bool ALONE = ROWS[0].y2 == ALL.y + 1 && ROWS.size() == 2 && ROWS[1].x1 == ALL.x && ROWS[1].x2 == ALL.x + ALL.w;
        // A circle of that radius has more rows than three.
        const auto END   = ROWS.size() == 3 && INSET >= 4 && ROWS[0].y2 == ALL.y + 1 && ROWS[1].x1 == ALL.x && ROWS[1].x2 == ALL.x + ALL.w && ROWS[2].y2 - ROWS[2].y1 == 1 ? ROWS[2].x1 - ALL.x : 0;
        if (END > 0)
            return SPanel{.box = ALL, .radius = std::min<double>(INSET, std::min(ALL.w, ALL.h) / 2), .there = std::clamp(1 - END / static_cast<double>(FADES), 0.0, 1.0)};
        radius           = ALONE ? INSET : std::pow(std::sqrt(INSET) + 0.5, 2) + 0.25;
    }
    return SPanel{.box = ALL, .radius = std::min(radius, std::min(ALL.w, ALL.h) / 2)};
}

std::vector<CRegion> Dynos::panesIn(const CRegion& region) {
    std::vector<CRegion> panes;
    for (const auto& RECT : region.getRects()) {
        const CBox BOX = {static_cast<double>(RECT.x1), static_cast<double>(RECT.y1), static_cast<double>(RECT.x2 - RECT.x1), static_cast<double>(RECT.y2 - RECT.y1)};
        CRegion    mine{BOX};
        const CBox NEAR = BOX.copy().expand(1);
        std::erase_if(panes, [&](const auto& pane) {
            if (pane.copy().intersect(NEAR).empty())
                return false;
            mine.add(pane);
            return true;
        });
        panes.push_back(mine);
    }
    std::ranges::sort(panes, {}, [](const auto& pane) { return pane.copy().getExtents().x; }); // each keeps its name from frame to frame
    return panes;
}

std::optional<Render::SBlurShape> Dynos::glassOf(const CRegion& region, const CBox& surface, double scale) {
    const auto PANEL = panelIn(region);
    if (!PANEL)
        return std::nullopt;
    auto box = PANEL->box;
    box.scale(scale).translate(surface.pos());
    // A full circle cannot say so: something has to be left of its top row.
    const double SMALL = std::min(PANEL->box.w, PANEL->box.h), RADIUS = 2 * PANEL->radius >= SMALL - 2 ? SMALL / 2 : PANEL->radius;
    return Render::SBlurShape{.box = box, .radius = static_cast<float>(RADIUS * scale), .roundingPower = static_cast<float>(cornerPower(RADIUS, SMALL))};
}

CRegion Dynos::glassRegion(SP<CWLSurfaceResource> surface) {
    if (const auto VIEW = Desktop::View::CWLSurface::fromResource(surface); VIEW && VIEW->m_hasBackgroundEffect && !VIEW->m_blurRegion.empty())
        return VIEW->m_blurRegion.copy();
    if (!surface || !surface->m_role || surface->m_role->role() != SURFACE_ROLE_XDG_SHELL)
        return {};
    const auto XDG = static_cast<CXDGSurfaceRole*>(surface->m_role.get())->m_xdgSurface.lock();
    if (!XDG || !XDG->m_popup)
        return {};
    const CBox WHOLE = {{}, surface->m_current.size};
    CBox       menu  = XDG->m_current.geometry.empty() ? WHOLE : XDG->m_current.geometry.intersection(WHOLE);
    menu.round();
    if (menu.w < 4 || menu.h < 4)
        return {};
    CRegion      region{menu};
    const double SHORTER = std::floor(std::min(MENU, std::min(menu.w, menu.h) / 2 - 1)); // of the top row: see panelIn. A menu does not tell how round it is
    region.subtract(CBox{menu.x, menu.y, SHORTER, 1}).subtract(CBox{menu.x + menu.w - SHORTER, menu.y, SHORTER, 1});
    return region;
}

CRegion Dynos::glassArea(const CRegion& region) {
    static auto PVARIANT = CConfigValue<Config::INTEGER>("decoration:blur:variant");
    const auto  PANEL    = *PVARIANT == static_cast<int>(Render::eBlurType::BLUR_ACRYLIC) ? panelIn(region) : std::nullopt;
    if (!PANEL)
        return region.copy();
    CRegion area;
    for (const auto& PANE : panesIn(region))
        area.add(PANE.copy().getExtents());
    return area;
}

// ---- how it looks ----------------------------------------------------------------
static std::map<std::string, SGlassLook> looks;
static std::string                       owner = "default";

void Dynos::setGlassLook(const std::string& name, const SGlassLook& look) {
    looks[name] = look;
}

void Dynos::glassBelongsTo(const std::string& name) {
    owner = looks.contains(name) ? name : "default";
}

const SGlassLook& Dynos::glassLook() {
    static const SGlassLook USUAL;
    const auto              KNOWN = looks.find(owner);
    return KNOWN == looks.end() ? USUAL : KNOWN->second;
}

static float linear(float v) {
    return v <= 0.04045F ? v / 12.92F : std::pow((v + 0.055F) / 1.055F, 2.4F);
}

// A new size takes half a millisecond to work out, so sizes are kept. A pane that grows goes through each size once.
static const Newton::SPane& paneFor(int half, double gravity, double wide) {
    static std::map<std::pair<int, int>, Newton::SPane> panes;
    static double                       at = 0;
    if (at != gravity || panes.size() > 400) {
        panes.clear();
        at = gravity;
    }
    const int WIDE = std::lround(wide * 50);
    half           = std::clamp(half, 1, static_cast<int>(8 * Newton::capillary(gravity, wide)) + 1);
    if (const auto KNOWN = panes.find({half, WIDE}); KNOWN != panes.end())
        return KNOWN->second;
    return panes[{half, WIDE}] = Newton::paneOf(half, gravity, WIDE / 50.0);
}

double Dynos::wideOf(double radius, double power) {
    return Newton::wideOf(radius / cornerReach(power));
}

std::optional<double> Dynos::steepUntil(double half, double wide, float slope) {
    const auto& PANE = paneFor(static_cast<int>(std::lround(half)), world().gravity, wide);
    for (int i = 0; i < Newton::SPane::N; ++i)
        if (PANE.at[i].first < slope)
            return PANE.reach * i * i / ((Newton::SPane::N - 1) * (Newton::SPane::N - 1));
    return std::nullopt;
}

void Dynos::bindGlass(Render::CRenderContext& ctx, WP<CShader> shader, const Render::SBlurShape& shape, const SGlassLook& LOOK) {
    const auto  GRAVITY = world().gravity;
    const float SCALE   = ctx.m_data.pMonitor ? ctx.m_data.pMonitor->m_scale : 1.F;
    const float WIDE    = wideOf(shape.radius / SCALE, shape.roundingPower);
    const auto& PANE    = paneFor(static_cast<int>(std::lround(std::min(shape.box.w, shape.box.h) / 2 / SCALE)), GRAVITY, WIDE);

    std::vector<float> at;
    at.reserve(2 * Newton::SPane::N);
    for (const auto& [slope, thick] : PANE.at) {
        at.push_back(slope);
        at.push_back(thick * SCALE);
    }
    const float BODY = linear(LOOK.dark ? 0x18 / 255.F : 0xfb / 255.F), TEXT = linear(LOOK.dark ? 0xf5 / 255.F : 0x1d / 255.F);
    shader->setUniform2fv(SHADER_GLASS_PANE, Newton::SPane::N, at);
    shader->setUniformFloat4(SHADER_GLASS_MEASURES, PANE.reach * SCALE, Newton::capillary(GRAVITY, WIDE) * SCALE, (LOOK.bend > 0 ? 5.F + 23.F * LOOK.bend : 0.F) * SCALE,
                             std::min(LOOK.blur / SGlassLook{}.blur, 1.F));
    shader->setUniformFloat4(SHADER_GLASS_LOOK, TEXT, LOOK.contrast, LOOK.shine, GLASS_MOVES * SCALE);
    shader->setUniformFloat2(SHADER_GLASS_WIDE, WIDE, LOOK.bend);
    shader->setUniformFloat4(SHADER_ACRYLIC_TINT, BODY, BODY, BODY, 0.55F - 0.5F * LOOK.clear);
}
