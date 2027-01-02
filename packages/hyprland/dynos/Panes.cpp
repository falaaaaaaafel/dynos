#include "Panes.hpp"
#include "Newton.hpp"
#include "Optics.hpp"
#include "Overview.hpp"
#include "Throw.hpp"

#include "../config/ConfigValue.hpp"
#include "../desktop/view/LayerSurface.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../output/Monitor.hpp"
#include "../output/MonitorResources.hpp"
#include "../render/OpenGL.hpp"
#include "../render/Renderer.hpp"
#include "../render/gl/GLFramebuffer.hpp"
#include "../render/pass/RendererHintsPassElement.hpp"
#include "../render/pass/SurfacePassElement.hpp"
#include "../render/pass/TexPassElement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

using namespace Dynos;
using namespace Render;
using namespace Render::GL;

// ---- who changed what ----------------------------------------------------------------
using Damages = std::map<const void*, CRegion>; // by the surface that caused it; nullptr: moved, opened, closed, faded, or not known

struct SNotes {
    Damages now, frame;
};

static const void*                   cause = nullptr;
static constexpr char                POINTER = 0; // stands for a surface over all others
static std::map<const void*, SNotes> notes;

CCause::CCause(const SP<CWLSurfaceResource>& surface) : m_before(cause) {
    cause = surface.get();
}

CCause::CCause(const SP<ITexture>& picture) : m_before(cause) {
    cause = picture.get();
}

CCause::CCause(SPointer) : m_before(cause) {
    cause = &POINTER;
}

CCause::~CCause() {
    cause = m_before;
}

static bool usesPanes() {
    static auto PVARIANT = CConfigValue<Config::INTEGER>("decoration:blur:variant");
    static auto PENABLED = CConfigValue<Config::INTEGER>("decoration:blur:enabled");
    return *PENABLED && *PVARIANT == static_cast<int>(eBlurType::BLUR_ACRYLIC);
}

static void simplify(CRegion& region, int most) {
    if (pixman_region32_n_rects(region.pixman()) > most)
        region = CRegion{region.getExtents()};
}

static void merge(Damages& into, Damages& from) {
    for (auto& [who, what] : from)
        simplify(into[who].add(what), 32);
    from.clear();
    if (into.size() > 64) { // nobody asked for them in a long time
        CRegion all;
        for (const auto& [who, what] : into)
            all.add(what);
        into.clear();
        into[nullptr] = all;
    }
}

void Dynos::damaged(const void* screen, const CRegion& region) {
    simplify(notes[screen].now[cause].add(region), 32);
}

void Dynos::frameBegins(const void* screen) {
    auto& all = notes[screen];
    merge(all.frame, all.now);
}

// ---- a pane ----------------------------------------------------------------------------
static constexpr float  LEVEL    = 0.30F; // GLASS_LEVEL in liquidglass.glsl
static constexpr double SMALL    = 2;     // how many times the picture of the level part is smaller
static constexpr int    KERNEL   = 8;     // how many pixels the blur looks to each side
static constexpr auto   LIFETIME = std::chrono::seconds(5);

namespace {
    // All that a finished pane depends on, but for what is behind it.
    struct SKey {
        CBox       box;
        float      radius = 0, power = 2;
        SGlassLook look;
        double     gravity = 0;
        float      sigma = 0, contrast = 1, brightness = 1, scale = 1;
        bool       operator==(const SKey&) const = default;
    };

    // A part of the edge: where on the screen it is, in which picture, and where in there.
    struct SStrip {
        CBox     box;
        int      picture = 0;
        Vector2D in;
    };
}

struct Dynos::SPane {
    const void*                       of  = nullptr; // a surface, or the picture of one that vanishes; only a name, for it may be gone
    int                               nth = 0;
    SKey                              key;
    CRegion                           stale; // changed since it was drawn
    CRegion                           missing; // never drawn
    Time::steady_tp                   used;

    CBox                              whole; // the pixels it touches
    CRegion                           level; // those of them that need nothing but the small picture
    std::vector<SStrip>               strips;
    std::array<Vector2D, 3>           sizes; // of the pictures: the level part, the edge above and below, the edge at the sides
    std::array<SP<CGLFramebuffer>, 3> pictures;
};

struct Dynos::SGlassScreen {
    std::vector<SP<SPane>>                           panes;
    std::map<int, std::array<SP<CGLFramebuffer>, 2>> scratch; // blurred, blurred in one direction; by how much smaller they are than the screen
};

SP<SGlassScreen> Dynos::makeGlassScreen() {
    return makeShared<SGlassScreen>();
}

// So little blur, or none, that every pixel counts: a picture of the level part that is half as wide would be too coarse.
static bool fine(float sigma) {
    return sigma <= 1.6F;
}

// What putting a square of pixels together and enlarging it softly again blur by themselves, as sigma^2 and in such squares.
static constexpr double UNASKED = 1.0 / 12 + 1.0 / 3;

// How many pixels of the screen are one in the blurred picture: the blur is then about one of those wide, which is enough to be smooth.
// The least that can be had from half the size is already done by making it smaller and larger again. So small that more hardly saves
// anything, it may be a little wider: what has to be drawn anew around a change (reachOf) doubles with each step.
static int shareOf(float sigma) {
    int share = sigma * sigma >= 4 * UNASKED ? 2 : 1;
    while (sigma / share > (share < 8 ? 1.6F : 2.F) && share < 16)
        share *= 2;
    return share;
}

// Below cards the glass is frosted: a plate that lets a little of it through, and softly. No second blur is worked out for that: it is the
// finished glass once more, with one pixel for a square of SOFT, which costs a sixty-fourth of it. Glass that is blurred itself is soft
// enough and is not looked at again. What is not as high as CARDED holds no card: the bar of the island, the Dock.
static constexpr double CARDED = 80, CARDRIM = 3; // no card comes as near as that to the rim, and the line of light is there
static constexpr int    CARDS  = 1000;            // the panes of a surface are counted from 0 on, and these from here
static constexpr float  FROST  = 0.86F;           // how much of the glass the plate covers when Constants asks for all of it
static constexpr int    SOFT   = 8;               // pixels
static bool frosted(const SKey& key) {
    return key.look.cards >= 0.02F && std::min(key.box.w, key.box.h) >= CARDED * key.scale;
}
static bool softened(const SKey& key) {
    return frosted(key) && fine(key.sigma);
}
// So far from a pixel of the glass the plate looks different with it.
static double softReach(const SKey& key) {
    return softened(key) ? 2 * SOFT : 0;
}
// The first square of the soft picture. The squares lie still on the screen: when a window moves, what shows in its cards does not shimmer.
static Vector2D softFrom(const SPane& pane) {
    return {std::floor(pane.whole.x / SOFT) * SOFT, std::floor(pane.whole.y / SOFT) * SOFT};
}

// How far from a change behind it the glass can look different.
static double reachOf(const SKey& key) {
    return shareOf(key.sigma) * (KERNEL + 4) + (movesOf(std::min(key.box.w, key.box.h) / 2 / key.scale) + 2) * key.scale;
}

// No further than this from the pane is the screen looked at. What is beyond counts as if it were like the last pixel.
static CBox surroundings(const SKey& key, const Vector2D& screen) {
    const double ROOM = std::ceil(2 * key.sigma + 8 * key.scale);
    const double X = std::floor(key.box.x - ROOM), Y = std::floor(key.box.y - ROOM);
    return CBox{X, Y, std::ceil(key.box.x + key.box.w + ROOM) - X, std::ceil(key.box.y + key.box.h + ROOM) - Y}.intersection({{}, screen});
}

static Vector2D roomy(double w, double h, int step) {
    return {std::ceil(w / step) * step, std::ceil(h / step) * step};
}

// Which part of the pane is drawn how. The middle ends where the surface gets steeper than LEVEL; with so little blur that the small
// picture of it would be too coarse there is none.
static void divide(SPane& pane) {
    const auto&  KEY = pane.key;
    const double X = std::floor(KEY.box.x), Y = std::floor(KEY.box.y), W = std::ceil(KEY.box.x + KEY.box.w) - X, H = std::ceil(KEY.box.y + KEY.box.h) - Y;
    const bool   CARD  = pane.nth >= CARDS; // a plate, which needs no picture
    const auto   STEEP = CARD ? std::optional<double>{CARDRIM} : steepUntil(std::min(KEY.box.w, KEY.box.h) / 2 / KEY.scale, wideOf(KEY.radius / KEY.scale, KEY.power), LEVEL);
    pane.whole         = {X, Y, W, H};
    pane.level         = {};
    pane.strips.clear();

    // At a corner the edge comes in by up to 1 - sqrt(1/2) of its radius.
    const double SIDE = STEEP ? std::ceil(*STEEP * KEY.scale) + 1 : 0, DEEP = STEEP ? std::ceil(*STEEP * KEY.scale + 0.3 * KEY.radius) + 1 : 0, CORNER = std::max(DEEP, std::ceil(KEY.radius) + 1.0);
    if (!STEEP || std::min(W, H) < 2 * CORNER + 8 || (fine(KEY.sigma) && !CARD)) {
        pane.sizes = {};
        if (CARD) {
            pane.level.add(CBox{X + SIDE, Y + CORNER, W - 2 * SIDE, H - 2 * CORNER});
            return;
        }
        pane.strips = {{.box = pane.whole, .picture = 1}};
        pane.sizes  = {softened(KEY) ? roomy(std::ceil(W / SOFT) + 1, std::ceil(H / SOFT) + 1, 4) : Vector2D{}, roomy(W, H, 32), Vector2D{}};
        return;
    }
    pane.level.add(CBox{X + SIDE, Y + CORNER, W - 2 * SIDE, H - 2 * CORNER}).add(CBox{X + CORNER, Y + SIDE, W - 2 * CORNER, H - 2 * SIDE}).add(CBox{X + DEEP, Y + DEEP, W - 2 * DEEP, H - 2 * DEEP});
    if (CARD) {
        for (int i = 1; i < 8; ++i) { // and along the round corner, in steps
            const double DOWN = KEY.radius * i / 8, ACROSS = KEY.radius * (1 - std::pow(1 - std::pow(1 - i / 8.0, KEY.power), 1 / KEY.power));
            pane.level.add(CBox{X + SIDE + std::ceil(ACROSS), Y + SIDE + std::ceil(DOWN), W - 2 * (SIDE + std::ceil(ACROSS)), H - 2 * (SIDE + std::ceil(DOWN))});
        }
        pane.sizes = {};
        return;
    }
    pane.strips = {{.box = {X, Y, W, DEEP}, .picture = 1, .in = Vector2D{}},
                   {.box = {X, Y + H - DEEP, W, DEEP}, .picture = 1, .in = Vector2D{0.0, DEEP}},
                   {.box = {X, Y + DEEP, DEEP, H - 2 * DEEP}, .picture = 2, .in = Vector2D{}},
                   {.box = {X + W - DEEP, Y + DEEP, DEEP, H - 2 * DEEP}, .picture = 2, .in = Vector2D{DEEP, 0.0}}};
    pane.sizes  = {roomy(std::ceil(W / SMALL) + 3, std::ceil(H / SMALL) + 3, 16), roomy(W, 2 * DEEP, 32), roomy(2 * DEEP, H - 2 * DEEP, 32)};
}

static Vector2D levelFrom(const SPane& pane) { // the first pixel of the small picture, in pixels as large as its own
    return {std::floor(pane.whole.x / SMALL) - 1, std::floor(pane.whole.y / SMALL) - 1};
}

// A picture is there, large enough, and not much larger than it needs to be.
static bool fits(const SP<CGLFramebuffer>& have, const Vector2D& need) {
    if (need.x * need.y <= 0)
        return true;
    return have && have->isAllocated() && have->m_size.x >= need.x && have->m_size.y >= need.y && have->m_size.x * have->m_size.y <= 4 * need.x * need.y + 65536;
}

static bool fits(const SPane& pane) {
    for (size_t i = 0; i < pane.sizes.size(); ++i)
        if (!fits(pane.pictures[i], pane.sizes[i]))
            return false;
    return true;
}

// The plate below the cards of a pane: where it is, and nothing that could be old.
static SP<SPanePlan> plateOf(const SPanePlan& glass) {
    auto plan       = makeShared<SPanePlan>();
    plan->pane      = makeShared<SPane>();
    plan->pane->of  = glass.pane->of;
    plan->pane->nth = CARDS + glass.pane->nth;
    plan->pane->key = glass.pane->key;
    divide(*plan->pane);
    plan->there  = glass.there * glass.pane->key.look.cards * (softened(glass.pane->key) ? 1.F : FROST);
    plan->hidden = glass.hidden;
    plan->shift  = glass.shift;
    return plan;
}

// ---- the plan --------------------------------------------------------------------------
static bool canPlan(CRenderContext& ctx) {
    static auto PSHADERBLEND = CConfigValue<Config::INTEGER>("render:use_shader_blur_blend");
    static auto PDEBUGPASS   = CConfigValue<Config::INTEGER>("debug:pass");
    static auto PCOLOURS     = CConfigValue<Config::INTEGER>("render:cm_enabled");
    const auto& DATA         = ctx.m_data;
    if (!usesPanes() || *PSHADERBLEND || *PDEBUGPASS || !DATA.pMonitor || !DATA.pMonitor->resources() || !g_pHyprOpenGL)
        return false;
    if (ctx.m_mode != RENDER_MODE_NORMAL || ctx.readOnlyEffects() || ctx.m_renderingSnapshot || ctx.m_renderingCapture || DATA.renderingTransformedSource || DATA.pMonitor->isMirror())
        return false;
    if (DATA.projectionType != RPT_MONITOR || DATA.mouseZoomFactor != 1.F || !DATA.currentFB || !DATA.currentFB->getTexture() || DATA.currentFB->m_size != DATA.pMonitor->m_transformedSize)
        return false;
    return !*PCOLOURS || !g_pHyprRenderer->workBufferImageDescription(ctx)->needsCM(NColorManagement::getDefaultImageDescription());
}

// The glass of something that is drawn as it is on the screen, but not for it (Overview.hpp): the pane that is kept, whatever is behind it
// now. What of it was never drawn shows the desktop.
static void planPortrait(CRenderContext& ctx, const std::vector<IPassElement*>& elements);

static bool still(const SRenderModifData* modif) {
    return !modif || !modif->enabled || modif->modifs.empty();
}

static CRegion inner(const CRegion& region, double scale, const Vector2D& at) { // whole pixels that are surely in it
    CRegion out;
    region.forEachRect([&](const auto& RECT) {
        const double X = std::ceil(RECT.x1 * scale + at.x), Y = std::ceil(RECT.y1 * scale + at.y), W = std::floor(RECT.x2 * scale + at.x) - X, H = std::floor(RECT.y2 * scale + at.y) - Y;
        if (W > 0 && H > 0)
            out.add(CBox{X, Y, W, H});
    });
    return out;
}

static const std::optional<SMorphed>* morphOf(IPassElement& element) {
    if (element.type() == EK_SURFACE)
        return &static_cast<CSurfacePassElement&>(element).m_data.morph;
    return element.type() == EK_TEXTURE ? &static_cast<CTexPassElement&>(element).m_data.morph : nullptr;
}

// Where the glass of a surface is and how much of it shows: the same as IElementRenderer::drawSurface and drawTex work out.
struct SWanted {
    CBox    box;    // the surface
    CRegion hidden; // the surface itself is opaque there
    SKey    key;
    float   alpha = 1;
    bool    cut   = false; // only where the surface is not empty
    float   there = 1;     // of the pane alone: it fades (SPanel)
    std::vector<std::pair<SKey, float>> more; // its other panes
};

enum class eGlass : uint8_t {
    NONE,  // it gets no glass at all
    OTHER, // it gets some, in the old way
    PANE,
};

static SKey keyOf(const SBlurShape& shape, const std::string& owner, double scale) {
    static auto PCONTRAST   = CConfigValue<Config::FLOAT>("decoration:blur:contrast");
    static auto PBRIGHTNESS = CConfigValue<Config::FLOAT>("decoration:blur:brightness");
    glassBelongsTo(owner);
    return {.box        = shape.box,
            .radius     = shape.radius,
            .power      = std::max(shape.roundingPower, 1.F),
            .look       = glassLook(),
            .gravity    = world().gravity,
            .sigma      = static_cast<float>(8 * glassLook().blur * scale),
            .contrast   = *PCONTRAST,
            .brightness = *PBRIGHTNESS,
            .scale      = static_cast<float>(scale)};
}

// `above`: the height of the title bar, which lies on the same pane.
static eGlass wanted(CRenderContext& ctx, CSurfacePassElement& element, double above, const SRenderModifData* modif, SWanted& out) {
    static auto PIGNOREOPACITY = CConfigValue<Config::INTEGER>("decoration:blur:ignore_opacity");
    const auto& DATA           = element.m_data;
    if (!DATA.popup && DATA.surfaceCounter != 0)
        return eGlass::NONE;
    if (!DATA.surface || !DATA.texture || !DATA.texture->ok())
        return eGlass::NONE;

    const double SCALE = ctx.m_data.pMonitor->m_scale;
    const auto   OWNER = Desktop::View::CWLSurface::fromResource(DATA.surface);
    if (OWNER && !OWNER->m_visibleRegion.empty())
        return eGlass::OTHER;

    const CBox SURFACE = element.getTexBox().scale(SCALE).round();
    if (SURFACE.w <= 1 || SURFACE.h <= 1)
        return eGlass::NONE;
    const bool SHEET = element.onSheet();
    out.box        = SHEET ? element.getBodyBox().scale(SCALE).round() : element.hasBody() ? element.getDrawBox().scale(SCALE).round() : SURFACE;
    CBox      pane = element.hasBody() ? element.getBodyBox().scale(SCALE).round() : SURFACE;
    pane.y -= std::round(above * SCALE);
    pane.h += std::round(above * SCALE);

    const float A = DATA.alpha * DATA.fadeAlpha * (OWNER ? OWNER->m_alphaModifier : 1.F);
    out.alpha     = (*PIGNOREOPACITY ? DATA.fadeAlpha : A * DATA.fadeAlpha) * (OWNER ? OWNER->m_overallOpacity : 1.F);
    out.cut       = DATA.discardMode & DISCARD_ALPHA;
    if (SHEET) {
        if (still(modif))
            out.hidden = inner(element.opaqueRegion(ctx), SCALE, {});
    } else if (A >= 1.F && std::round(DATA.surface->m_current.size.x * SCALE) == SURFACE.w && std::round(DATA.surface->m_current.size.y * SCALE) == SURFACE.h) {
        CRegion rest{CBox{{}, DATA.surface->m_current.size}};
        if (rest.subtract(DATA.surface->m_current.opaque).empty())
            return eGlass::NONE; // nothing would be seen of it
        if (out.box == SURFACE && still(modif))
            out.hidden = inner(DATA.surface->m_current.opaque, SCALE, SURFACE.pos());
    }

    if (!still(modif)) {
        auto change = *modif;
        change.applyToBox(out.box);
        change.applyToBox(pane);
        if (std::abs(pane.rot) >= 0.0001F)
            return eGlass::OTHER;
    }

    SBlurShape shape{.box = pane, .radius = DATA.dontRound ? 0.F : std::max(DATA.rounding - 1.F, 0.F), .roundingPower = DATA.dontRound ? 2.F : DATA.roundingPower};
    if (!element.hasBody())
        if (const auto REGION = glassRegion(DATA.surface); !REGION.empty()) {
            const auto  OWN = DATA.pLS ? panesIn(REGION) : std::vector<CRegion>{REGION};
            std::vector<SBlurShape> shapes;
            std::vector<float>      there;
            for (const auto& ONE : OWN)
                if (const auto PANEL = glassOf(ONE, pane, SCALE); PANEL && PANEL->box.w >= 1 && PANEL->box.h >= 1) {
                    shapes.push_back(*PANEL);
                    there.push_back(panelIn(ONE)->there);
                }
            if (shapes.empty())
                return eGlass::NONE;
            shape     = shapes[0];
            out.there = there[0];
            for (size_t i = 1; i < shapes.size(); ++i)
                out.more.emplace_back(keyOf(shapes[i], DATA.pLS->m_namespace, SCALE), there[i]);
        }
    if (shape.box.w < 1 || shape.box.h < 1)
        return eGlass::NONE;

    out.key = keyOf(shape, DATA.pLS ? DATA.pLS->m_namespace : "window", SCALE);
    return eGlass::PANE;
}

// A menu that opens or closes.
static eGlass wanted(CRenderContext& ctx, const SMorphed& morph, const SRenderModifData* modif, SWanted& out) {
    if (morph.glass <= 0)
        return eGlass::NONE;
    const double SCALE = ctx.m_data.pMonitor->m_scale;
    SBlurShape   shape = {.box = SMorphed::pixels(morph.shape, SCALE), .radius = static_cast<float>(morph.radius * SCALE), .roundingPower = static_cast<float>(morph.power)};
    if (!still(modif)) {
        auto change = *modif;
        change.applyToBox(shape.box);
        if (std::abs(shape.box.rot) >= 0.0001F)
            return eGlass::OTHER;
    }
    if (shape.box.w < 2 || shape.box.h < 2)
        return eGlass::NONE;
    shape.radius = std::min(shape.radius, static_cast<float>(std::min(shape.box.w, shape.box.h) / 2));
    out.box      = shape.box;
    out.alpha    = morph.glass;
    out.key      = keyOf(shape, morph.paneOf, SCALE);
    return eGlass::PANE;
}

// The picture of a panel that has gone and fades away with its glass.
static eGlass wanted(CRenderContext& ctx, CTexPassElement& element, const SRenderModifData* modif, SWanted& out) {
    static auto PIGNOREOPACITY = CConfigValue<Config::INTEGER>("decoration:blur:ignore_opacity");
    const auto& DATA           = element.m_data;
    if (!DATA.blur || DATA.pane.empty() || DATA.blurShapeInvalid || DATA.forceBlurBlend || DATA.motionBlur.enabled || DATA.surface || !DATA.tex || !DATA.tex->ok())
        return eGlass::OTHER;
    const double SCALE = ctx.m_data.pMonitor->m_scale;
    if (DATA.box.w < 1 || DATA.box.h < 1)
        return eGlass::NONE;
    // The picture is as large as the screen, or it shrinks, and the glass in it as well.
    const auto SHARE = DATA.box.size() / ctx.m_data.pMonitor->m_transformedSize;
    out.box   = DATA.box;
    out.alpha = (*PIGNOREOPACITY ? DATA.blurA : DATA.a * DATA.blurA) * DATA.overallA;
    out.cut   = DATA.ignoreAlpha.has_value() || (DATA.discardMode & DISCARD_ALPHA);
    if (!still(modif)) {
        auto change = *modif;
        change.applyToBox(out.box);
        if (std::abs(out.box.rot) >= 0.0001F)
            return eGlass::OTHER;
    }
    std::vector<SKey> keys;
    for (const auto& ONE : panesIn(DATA.pane)) {
        auto shape = glassOf(ONE, DATA.box, SCALE);
        if (!shape)
            continue;
        shape->box = {DATA.box.pos() + (shape->box.pos() - DATA.box.pos()) * SHARE, shape->box.size() * SHARE};
        shape->radius *= std::min(SHARE.x, SHARE.y);
        if (!still(modif)) {
            auto change = *modif;
            change.applyToBox(shape->box);
        }
        if (shape->box.w >= 1 && shape->box.h >= 1)
            keys.push_back(keyOf(*shape, DATA.paneOf, SCALE));
    }
    if (keys.empty())
        return eGlass::NONE;
    out.key = keys[0];
    for (size_t i = 1; i < keys.size(); ++i)
        out.more.emplace_back(keys[i], 1.F);
    return eGlass::PANE;
}

// Whose doing a damage can be. Everything else that is drawn (shadows, borders, plain boxes) has no name, and nor has its damage.
static const void* nameOf(IPassElement& element) {
    if (const auto* SURFACE = element.surfaceElement())
        return SURFACE->m_data.surface.get();
    return element.type() == EK_TEXTURE ? static_cast<CTexPassElement&>(element).m_data.tex.get() : nullptr;
}

SFrameGlass Dynos::planGlass(CRenderContext& ctx, const std::vector<IPassElement*>& elements) {
    for (auto* element : elements) {
        element->glass.reset();
        if (auto* surface = element->surfaceElement())
            surface->glass.reset();
        if (element->type() == EK_TEXTURE)
            static_cast<CTexPassElement*>(element)->m_data.glass.reset();
    }
    if (CPortrait::now()) {
        planPortrait(ctx, elements);
        return {};
    }
    if (!canPlan(ctx))
        return {};

    const auto MONITOR = ctx.m_data.pMonitor.lock();
    auto&      screen  = MONITOR->resources()->m_glass;
    if (!screen)
        screen = makeGlassScreen();
    const CBox   SCREEN = {{}, MONITOR->m_transformedSize};
    const double SCALE  = MONITOR->m_scale;
    const auto   NOW    = Time::steadyNow();

    Damages      damages = std::move(notes[&MONITOR->m_damage].frame);
    notes[&MONITOR->m_damage].frame.clear();

    // What of the screen is covered by something opaque further up, for each surface with glass; and what the renderer moves them by.
    std::vector<const SRenderModifData*> modifs(elements.size(), ctx.m_data.renderModif.modifs.empty() ? nullptr : &ctx.m_data.renderModif);
    std::set<const void*>                here;
    const SRenderModifData*              modif = modifs.empty() ? nullptr : modifs[0];
    for (size_t i = 0; i < elements.size(); ++i) {
        if (elements[i]->type() == EK_HINTS) {
            const auto& HINT = static_cast<CRendererHintsPassElement*>(elements[i])->m_data.renderModif;
            if (HINT)
                modif = &*HINT;
        } else if (const auto NAME = nameOf(*elements[i]))
            here.insert(NAME);
        modifs[i] = modif;
    }
    std::vector<CRegion> covered(elements.size());
    CRegion              cover;
    for (size_t i = elements.size(); i-- > 0;) {
        if (!elements[i]->surfaceElement())
            continue;
        covered[i] = cover;
        if (still(modifs[i]))
            cover.add(inner(elements[i]->opaqueRegion(ctx), SCALE, {}));
    }

    CRegion behind, any;
    for (const auto& [who, what] : damages) {
        if (who == &POINTER)
            continue;
        any.add(what);
        if (!who || !here.contains(who))
            behind.add(what);
    }

    SFrameGlass                all;
    std::map<const void*, int> times;
    const auto                 becomesStale = [&](SPane& pane, const CRegion& what) {
        if (what.empty())
            return;
        CRegion near = what.copy().intersect(surroundings(pane.key, MONITOR->m_transformedSize));
        if (!near.empty())
            simplify(pane.stale.add(near.expand(std::ceil(reachOf(pane.key) + softReach(pane.key))).intersect(pane.whole)), 16);
    };

    std::set<const SPane*> seen;
    for (size_t i = 0; i < elements.size(); ++i) {
        auto&      element = *elements[i];
        const auto NAME    = nameOf(element);
        if (!NAME)
            continue;
        const auto OWN  = damages.find(NAME);
        const auto DONE = [&] {
            if (OWN != damages.end())
                behind.add(OWN->second);
        };
        // Someone takes a portrait of this window after this frame, and that shows also what others cover now.
        const bool ASKED = element.surfaceElement() && portraitAsked(element.surfaceElement()->m_data.pWindow);
        if (ASKED)
            ctx.m_data.noSimplify = true;

        SWanted want;
        CBox    clip;
        auto    kind = eGlass::OTHER;
        if (const auto MORPH = morphOf(element); MORPH && *MORPH)
            kind = wanted(ctx, **MORPH, modifs[i], want);
        else if (element.type() == EK_TEXTURE) {
            kind = wanted(ctx, static_cast<CTexPassElement&>(element), modifs[i], want);
            clip = static_cast<CTexPassElement&>(element).m_data.clipBox;
        } else if (element.needsLiveBlurCached) {
            kind = wanted(ctx, *element.surfaceElement(), element.barAbove(), modifs[i], want);
            clip = element.surfaceElement()->m_data.clipBox;
        }
        if (kind == eGlass::NONE)
            element.needsLiveBlurCached = false;
        if (kind != eGlass::PANE) {
            DONE();
            continue;
        }

        // A surface with several panes: all of them are worked out before the first is drawn, so none shows another.
        const auto paneOf = [&](const SKey& KEY, float there, int NTH) {
            auto      it  = std::ranges::find_if(screen->panes, [&](const auto& pane) { return pane->nth == NTH && pane->of == NAME; });
            if (it == screen->panes.end()) {
                screen->panes.emplace_back(makeShared<SPane>());
                it         = std::prev(screen->panes.end());
                (*it)->of  = NAME;
                (*it)->nth = NTH;
            }
            auto& pane = **it;
            pane.used  = NOW;
            seen.insert(&pane);
            if (pane.key != KEY) {
                pane.key = KEY;
                divide(pane);
                pane.stale = pane.missing = pane.whole;
            }
            if (!fits(pane))
                pane.stale = pane.missing = pane.whole;
            becomesStale(pane, behind);

            auto plan   = makeShared<SPanePlan>();
            plan->pane  = *it;
            plan->there = there;
            plan->hidden = want.hidden;
            plan->fresh = CRegion{want.box}.intersect(SCREEN).subtract(want.hidden);
            if (!ASKED)
                plan->fresh.subtract(covered[i]);
            if (softened(pane.key)) // the plate beside something that covers the glass looks at the glass below that
                plan->fresh.expand(softReach(pane.key)).intersect(SCREEN);
            plan->fresh.intersect(pane.stale);
            simplify(plan->fresh, 12);
            if (!plan->fresh.empty())
                plan->needs = plan->fresh.copy().expand(std::ceil(reachOf(pane.key))).intersect(surroundings(pane.key, MONITOR->m_transformedSize));

            // The pane, but for its round corners and its outermost pixels.
            if (want.alpha * there >= 1.F && !want.cut) {
                const double IN = std::ceil(pane.key.radius) + 1;
                const auto&  P  = pane.whole;
                if (P.w > 2 * IN && P.h > 2 * IN)
                    plan->solid.add(CBox{P.x + 1, P.y + IN, P.w - 2, P.h - 2 * IN}).add(CBox{P.x + IN, P.y + 1, P.w - 2 * IN, P.h - 2}).intersect(want.box).intersect(SCREEN);
                if (!clip.empty())
                    plan->solid.intersect(clip);
            }

            all.fresh.add(plan->fresh);
            all.needs.add(plan->needs);
            return plan;
        };
        const auto planFor = [&](const SKey& KEY, float there) {
            const int  NTH  = times[NAME]++;
            const auto PLAN = paneOf(KEY, there, NTH);
            if (frosted(KEY))
                PLAN->cards = plateOf(*PLAN);
            return PLAN;
        };
        const auto plan  = planFor(want.key, want.there);
        CRegion    fresh = plan->fresh;
        auto       last  = plan;
        for (const auto& [KEY, THERE] : want.more) {
            last->next = planFor(KEY, THERE);
            last       = last->next;
            plan->needs.add(last->needs);
            plan->solid.add(last->solid);
            fresh.add(last->fresh);
        }
        behind.add(fresh);
        element.needsLiveBlurCached = false;
        element.glass               = plan;
        if (auto* surface = element.surfaceElement())
            surface->glass = plan;
        if (element.type() == EK_TEXTURE)
            static_cast<CTexPassElement&>(element).m_data.glass = plan;
        DONE();
    }

    // Panes that are not in this frame may come back. Nobody knows then what was behind them, so everything counts. Below the overview
    // the windows are not drawn, and their glass has to be there when a picture of one is taken again.
    const bool AWAY = !!overviewOn(MONITOR);
    for (const auto& pane : screen->panes)
        if (!seen.contains(pane.get()))
            becomesStale(*pane, any);
    std::erase_if(screen->panes, [&](const auto& pane) {
        if (AWAY)
            pane->used = NOW;
        return NOW - pane->used > LIFETIME;
    });
    return all;
}

bool Dynos::glassKept(PHLWINDOW window) {
    const auto MONITOR = window ? window->m_monitor.lock() : nullptr;
    const auto SCREEN  = MONITOR && MONITOR->resources() ? MONITOR->resources()->m_glass : nullptr;
    const auto SURFACE = window && window->wlSurface() ? window->wlSurface()->resource() : nullptr;
    if (!SCREEN || !SURFACE)
        return false;
    bool any = false;
    for (const auto& pane : SCREEN->panes) {
        if (pane->of != SURFACE.get())
            continue;
        if (!pane->missing.empty() || !fits(*pane))
            return false;
        any = true;
    }
    return any;
}

static void planPortrait(CRenderContext& ctx, const std::vector<IPassElement*>& elements) {
    const auto& PORTRAIT = *CPortrait::now();
    const auto  MONITOR  = ctx.m_data.pMonitor.lock();
    const bool  PANES    = usesPanes() && MONITOR && MONITOR->resources() && g_pHyprOpenGL;
    if (PANES && !MONITOR->resources()->m_glass)
        MONITOR->resources()->m_glass = makeGlassScreen();

    std::map<const void*, int> times;
    for (auto* each : elements) {
        auto& element = *each;
        auto* surface = element.surfaceElement();
        if (!element.needsLiveBlurCached && !(surface && surface->m_data.morph))
            continue;
        SWanted want;
        auto    kind = eGlass::OTHER;
        if (surface && PANES)
            kind = surface->m_data.morph ? wanted(ctx, *surface->m_data.morph, nullptr, want) : wanted(ctx, *surface, element.barAbove(), nullptr, want);
        element.needsLiveBlurCached = false; // what has been drawn so far is not what is behind it
        if (kind != eGlass::PANE) {
            if (kind == eGlass::OTHER && surface && !surface->m_data.morph)
                surface->m_data.blur = false;
            continue;
        }

        const auto& KEPT   = MONITOR->resources()->m_glass->panes;
        const auto  NAME   = nameOf(element);
        const auto  paneOf = [&](const SKey& here, float there, int nth) -> SP<SPanePlan> {
            auto plan    = makeShared<SPanePlan>();
            plan->there  = there;
            plan->hidden = want.hidden;
            auto key     = here;
            key.box.translate(PORTRAIT.m_at);
            // It may have been drawn at another place since: on a desktop that slides, or before the window moved.
            const auto IT = std::ranges::find_if(KEPT, [&](const auto& pane) {
                auto moved = key;
                moved.box  = {pane->key.box.pos(), key.box.size()};
                return pane->nth == nth && pane->of == NAME && pane->key == moved && fits(*pane);
            });
            if (IT != KEPT.end()) {
                plan->pane  = *IT;
                plan->shift = plan->pane->key.box.pos() - here.box.pos();
                plan->fresh = CRegion{plan->pane->whole}.subtract(want.hidden.copy().translate(plan->shift)).expand(softReach(key)).intersect(plan->pane->missing);
                plan->pane->used = Time::steadyNow();
            } else {
                plan->pane      = makeShared<SPane>();
                plan->pane->of  = NAME;
                plan->pane->nth = nth;
                plan->pane->key = key;
                divide(*plan->pane);
                plan->pane->stale = plan->pane->missing = plan->fresh = plan->pane->whole;
                plan->shift       = PORTRAIT.m_at;
            }
            if (!plan->fresh.empty() && !PORTRAIT.m_behind)
                return nullptr;
            plan->from = PORTRAIT.m_behind;
            return plan;
        };
        const auto planFor = [&](const SKey& KEY, float there) {
            const int  NTH  = times[NAME]++;
            const auto PLAN = paneOf(KEY, there, NTH);
            if (PLAN && frosted(KEY))
                PLAN->cards = plateOf(*PLAN);
            return PLAN;
        };
        const auto plan = planFor(want.key, want.there);
        auto       last = plan;
        for (const auto& [KEY, THERE] : want.more) {
            const auto NEXT = planFor(KEY, THERE);
            if (NEXT && last) {
                last->next = NEXT;
                last       = NEXT;
            }
        }
        if (!plan) {
            if (!surface->m_data.morph)
                surface->m_data.blur = false;
            continue;
        }
        element.glass = surface->glass = plan;
    }
}

// ---- drawing ---------------------------------------------------------------------------
static CRegion squares(const CRegion& region, double size, int more, const Vector2D& from = {}) { // the squares of this size that it touches
    CRegion out;
    region.forEachRect([&](const auto& RECT) {
        const double X = std::floor(RECT.x1 / size) - more, Y = std::floor(RECT.y1 / size) - more;
        out.add(CBox{X - from.x, Y - from.y, std::ceil(RECT.x2 / size) + more - X, std::ceil(RECT.y2 / size) + more - Y});
    });
    return out;
}

static void fill(CRenderContext& ctx, WP<CShader> shader, const CRegion& where) {
    static constexpr std::array<GLfloat, 9> ALL = {2, 0, -1, 0, 2, -1, 0, 0, 1}; // the whole picture; the scissors do the rest
    shader->setUniformMatrix3fv(SHADER_PROJ, 1, GL_TRUE, ALL);
    glBindVertexArray(shader->getUniformLocation(SHADER_SHADER_VAO));
    where.forEachRect([&](const auto& RECT) {
        g_pHyprOpenGL->scissor(ctx, &RECT, false);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    });
    glBindVertexArray(0);
}

static void look(int unit, const SP<ITexture>& texture) {
    g_pHyprOpenGL->setActiveTexture(GL_TEXTURE0 + unit);
    texture->bind();
    texture->setTexParameter(GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    texture->setTexParameter(GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

static SP<CGLFramebuffer> picture(const Vector2D& size, DRMFormat format) {
    auto fb = dynamicPointerCast<CGLFramebuffer>(g_pHyprRenderer->createFB("glass"));
    fb->alloc(size.x, size.y, format);
    return fb;
}

// A pane that grows, as a menu does when it opens, will be larger still in the next frame: it gets some room, so that a new picture is
// needed three or four times on the way and not for each frame.
static Vector2D withRoom(const SP<CGLFramebuffer>& before, const Vector2D& need) {
    const auto GROWN = [](double had, double needs) { return had > 0 && needs > had ? std::ceil(needs * 1.4 / 16) * 16 : needs; };
    return before && before->isAllocated() ? Vector2D{GROWN(before->m_size.x, need.x), GROWN(before->m_size.y, need.y)} : need;
}

// The blur as weights for pairs of pixels: the graphics card mixes two in one look. The square that was put together before and the soft
// enlarging after it blur as well, so that is taken off.
static std::vector<float> kernelOf(double sigma, int share) {
    const double       S = std::max(share == 1 ? sigma : std::sqrt(std::max(sigma * sigma - UNASKED, 0.0)), 0.05);
    const auto         G = [&](int i) { return std::exp(-i * i / (2 * S * S)); };
    std::vector<float> out{0.F, 1.F};
    double             sum = 1;
    for (int i = 1; i < KERNEL; i += 2) {
        const double W = G(i) + G(i + 1);
        out.push_back(W > 0 ? (i * G(i) + (i + 1) * G(i + 1)) / W : i);
        out.push_back(W);
        sum += 2 * W;
    }
    for (size_t i = 1; i < out.size(); i += 2)
        out[i] /= sum;
    return out;
}

void Dynos::refreshGlass(CRenderContext& ctx, const SP<SPanePlan>& plan) {
    if (!plan)
        return;
    refreshGlass(ctx, plan->next);
    if (plan->fresh.empty())
        return;
    auto&      pane   = *plan->pane;
    const auto SCREEN = ctx.m_data.pMonitor->resources()->m_glass;
    const auto SOURCE = plan->from ? plan->from : !ctx.m_backdropCaptures.empty() && ctx.m_backdropCaptures.back().framebuffer ? ctx.m_backdropCaptures.back().framebuffer : ctx.m_data.currentFB;
    if (!SCREEN || !SOURCE || !SOURCE->getTexture())
        return;

    auto&             gl     = *g_pHyprOpenGL;
    const auto        BEFORE = gl.blendEnabled();
    const auto        GUARD  = g_pHyprRenderer->bindTempFB(ctx, ctx.m_data.currentFB); // the binding is as it was afterwards
    const CScopeGuard RESTORE([&] {
        gl.setActiveTexture(GL_TEXTURE0);
        gl.blend(BEFORE);
    });
    gl.blend(false);
    gl.setCapStatus(GL_STENCIL_TEST, false);

    const auto&    KEY   = pane.key;
    const int      SHARE = shareOf(KEY.sigma);
    const Vector2D SIZE  = {std::ceil(SOURCE->m_size.x / SHARE), std::ceil(SOURCE->m_size.y / SHARE)};
    auto& scratch = SCREEN->scratch[SHARE];
    for (auto& fb : scratch)
        if (!fb || fb->m_size != SIZE)
            fb = picture(SIZE, DRM_FORMAT_ABGR2101010);
    for (size_t i = 0; i < pane.sizes.size(); ++i)
        if (pane.sizes[i].x * pane.sizes[i].y > 0) {
            if (!fits(pane.pictures[i], pane.sizes[i]))
                pane.pictures[i] = picture(withRoom(pane.pictures[i], pane.sizes[i]), i == 0 ? DRM_FORMAT_ABGR2101010 : DRM_FORMAT_ABGR8888);
        } else
            pane.pictures[i].reset();

    const CBox NEAR  = surroundings(KEY, SOURCE->m_size);
    const auto LIMIT = [&](const WP<CShader>& shader) { shader->setUniformFloat4(SHADER_GLASS_LIMIT, NEAR.x, NEAR.y, NEAR.x + NEAR.w, NEAR.y + NEAR.h); };
    const auto USE   = [&](ePreparedFragmentShader which) {
        auto shader = gl.useShader(gl.getShaderVariant(which));
        LIMIT(shader);
        shader->setUniformInt(SHADER_TEX, 0);
        shader->setUniformInt(SHADER_GLASS_SHARE, SHARE);
        return shader;
    };

    // What each step needs of the one before.
    const CRegion ALL     = squares(CRegion{NEAR}, SHARE, 2).intersect(CBox{{}, SIZE});
    CRegion       blurred = squares(plan->fresh.copy().expand(std::ceil(movesOf(std::min(KEY.box.w, KEY.box.h) / 2 / KEY.scale) * KEY.scale) + 2), SHARE, 3).intersect(ALL);
    simplify(blurred, 4);
    CRegion across = blurred.copy().expand(KERNEL + 1).intersect(ALL);
    simplify(across, 4);
    CRegion gathered = across.copy().expand(KERNEL + 1).intersect(ALL);
    simplify(gathered, 4);

    const auto& [soft, half] = scratch;
    {
        look(0, SOURCE->getTexture());
        soft->bind();
        auto shader = USE(SH_FRAG_GLASSGATHER);
        shader->setUniformFloat(SHADER_CONTRAST, KEY.contrast);
        shader->setUniformFloat(SHADER_BRIGHTNESS, KEY.brightness);
        shader->setUniformFloat4(SHADER_GLASS_FROM, 0, 0, fine(KEY.sigma) && SHARE == 2, 0);
        fill(ctx, shader, gathered);
    }
    if (const auto KERNELS = kernelOf(KEY.sigma / SHARE, SHARE); KERNELS[3] > 0.0002F) { // else each pixel would only be itself again
        auto shader = USE(SH_FRAG_GLASSBLUR);
        shader->setUniform2fv(SHADER_GLASS_KERNEL, 5, KERNELS);
        look(0, soft->getTexture());
        half->bind();
        shader->setUniformFloat2(SHADER_GLASS_STEP, 1, 0);
        fill(ctx, shader, across);
        look(0, half->getTexture());
        soft->bind();
        shader->setUniformFloat2(SHADER_GLASS_STEP, 0, 1);
        fill(ctx, shader, blurred);
    }

    const SBlurShape SHAPE = {.box = KEY.box, .radius = KEY.radius, .roundingPower = KEY.power};
    const auto       BODY  = [&](ePreparedFragmentShader which) {
        auto shader = USE(which);
        shader->setUniformFloat4(SHADER_ACRYLIC_EXTENT, KEY.box.x, KEY.box.y, KEY.box.w, KEY.box.h);
        shader->setUniformFloat(SHADER_ACRYLIC_RADIUS, KEY.radius);
        shader->setUniformFloat(SHADER_ACRYLIC_ROUNDING_POWER, KEY.power);
        bindGlass(ctx, shader, SHAPE, KEY.look);
        return shader;
    };
    look(0, soft->getTexture());
    if (CRegion level = plan->fresh.copy().intersect(pane.level); !level.empty()) {
        const auto FROM = levelFrom(pane);
        pane.pictures[0]->bind();
        auto shader = BODY(SH_FRAG_GLASSLEVEL);
        shader->setUniformFloat4(SHADER_GLASS_FROM, FROM.x, FROM.y, 0, 0);
        fill(ctx, shader, squares(level, SMALL, 1, FROM).intersect(CBox{{}, pane.pictures[0]->m_size}));
    }
    if (CRegion edge = plan->fresh.copy().intersect(pane.whole).subtract(pane.level); !edge.empty()) {
        auto shader = BODY(SH_FRAG_GLASSRIM);
        for (const auto& STRIP : pane.strips) {
            CRegion part = edge.copy().intersect(STRIP.box);
            if (part.empty())
                continue;
            const auto FROM = STRIP.box.pos() - STRIP.in;
            pane.pictures[STRIP.picture]->bind();
            shader->setUniformFloat4(SHADER_GLASS_FROM, FROM.x, FROM.y, fine(KEY.sigma), 0);
            fill(ctx, shader, part.translate(-FROM));
        }
    }
    if (softened(KEY)) {
        const auto  FROM = softFrom(pane), IN = pane.whole.pos() - FROM;
        const CBox  SEEN = pane.whole.copy().intersection({{}, SOURCE->m_size}).translate(-pane.whole.pos());
        look(0, pane.pictures[1]->getTexture());
        pane.pictures[0]->bind();
        auto shader = USE(SH_FRAG_GLASSGATHER);
        shader->setUniformInt(SHADER_GLASS_SHARE, SOFT);
        shader->setUniformFloat4(SHADER_GLASS_LIMIT, SEEN.x, SEEN.y, SEEN.x + SEEN.w, SEEN.y + SEEN.h);
        shader->setUniformFloat(SHADER_CONTRAST, 1);
        shader->setUniformFloat(SHADER_BRIGHTNESS, 1);
        shader->setUniformFloat4(SHADER_GLASS_FROM, IN.x, IN.y, 0, 0);
        fill(ctx, shader, squares(plan->fresh, SOFT, 0, FROM / SOFT).intersect(CBox{{}, pane.pictures[0]->m_size}));
    }
    pane.stale.subtract(plan->fresh);
    pane.missing.subtract(plan->fresh);
    plan->fresh.clear(); // an app below a title bar is drawn in two parts, and the first is there when the second is drawn
}

// What it is that lies on the pane, and where the place of a pixel of the screen is in it.
struct SOver {
    SP<ITexture>         surface;
    std::array<float, 4> at = {0, 0, 0, 0}, limit = {0, 0, 1, 1};
};

// `glass`: what a plate lies on.
static void lay(CRenderContext& ctx, SPanePlan& plan, float alpha, const CRegion& all, const SOver& over = {}, const SPane* glass = nullptr) {
    static auto PNOISE      = CConfigValue<Config::FLOAT>("decoration:blur:noise");
    static auto PBRIGHTNESS = CConfigValue<Config::FLOAT>("decoration:blur:brightness");
    alpha *= plan.there;
    if (alpha <= 0 || !fits(*plan.pane))
        return;
    const auto where = all.copy().subtract(plan.hidden).translate(plan.shift); // the surface is opaque there, and the picture was not kept up to date (planGlass)
    if (where.empty())
        return;
    const auto HERE = [&](const CRegion& there) { return plan.shift == Vector2D{} ? there.copy() : there.copy().translate(-plan.shift); };
    auto&      gl     = *g_pHyprOpenGL;
    const auto BEFORE = gl.blendEnabled();
    auto&      pane   = *plan.pane;
    auto       shader = gl.useShader(gl.getShaderVariant(SH_FRAG_GLASSPAINT));
    shader->setUniformInt(SHADER_TEX, 0);
    shader->setUniformFloat(SHADER_ALPHA, alpha);
    shader->setUniformFloat(SHADER_NOISE, *PNOISE);
    shader->setUniformFloat(SHADER_BRIGHTNESS, std::min(*PBRIGHTNESS, 1.F));
    shader->setUniformInt(SHADER_GLASS_OVER, over.surface ? 1 : 0);
    shader->setUniformFloat4(SHADER_GLASS_OVER_AT, over.at[0], over.at[1], over.at[2], over.at[3]);
    shader->setUniformFloat4(SHADER_GLASS_LIMIT, over.limit[0], over.limit[1], over.limit[2], over.limit[3]);
    // The plate below cards is a grey that is neither the glass nor the card, and its grain stays where it is when the window moves.
    const float PLATE = pane.nth < CARDS ? 0.F : pane.key.look.dark ? 0.28F : 0.955F;
    const bool  SOFTLY = glass && softened(glass->key) && glass->pictures[0] && glass->pictures[0]->isAllocated();
    shader->setUniformFloat4(SHADER_ACRYLIC_TINT, PLATE, PLATE, pane.key.look.dark ? PLATE + 0.01F : PLATE, PLATE <= 0 ? 0.F : SOFTLY ? FROST : 1.F);
    // The first time a picture of an app is used nobody has said yet how it is read, and it would count as one card all over: the glass flashed.
    if (over.surface)
        look(1, over.surface);
    if (PLATE > 0) {
        gl.blend(true);
        const auto SIZE = SOFTLY ? glass->pictures[0]->m_size * SOFT : Vector2D{1, 1}, IN = SOFTLY ? glass->whole.pos() - softFrom(*glass) : Vector2D{};
        if (SOFTLY)
            look(0, glass->pictures[0]->getTexture());
        shader->setUniformFloat2(SHADER_GLASS_STEP, IN.x, IN.y);
        shader->setUniformFloat4(SHADER_GLASS_FROM, pane.whole.x - plan.shift.x, pane.whole.y - plan.shift.y, 1 / SIZE.x, 1 / SIZE.y);
        fill(ctx, shader, HERE(where.copy().intersect(pane.level)));
        gl.blend(BEFORE);
        return;
    }

    if (CRegion level = where.copy().intersect(pane.level); !level.empty()) {
        const auto FROM = levelFrom(pane) * SMALL, SIZE = pane.pictures[0]->m_size * SMALL;
        look(0, pane.pictures[0]->getTexture());
        shader->setUniformFloat4(SHADER_GLASS_FROM, FROM.x - plan.shift.x, FROM.y - plan.shift.y, 1 / SIZE.x, 1 / SIZE.y);
        gl.blend(alpha < 1.F || over.surface);
        fill(ctx, shader, HERE(level));
    }
    gl.blend(true);
    const CRegion EDGE = where.copy().intersect(pane.whole).subtract(pane.level);
    for (const auto& STRIP : pane.strips) {
        const CRegion PART = EDGE.copy().intersect(STRIP.box);
        if (PART.empty())
            continue;
        const auto& FB   = pane.pictures[STRIP.picture];
        const auto  FROM = STRIP.box.pos() - STRIP.in;
        look(0, FB->getTexture());
        shader->setUniformFloat4(SHADER_GLASS_FROM, FROM.x - plan.shift.x, FROM.y - plan.shift.y, 1 / FB->m_size.x, 1 / FB->m_size.y);
        fill(ctx, shader, HERE(PART));
    }
    gl.blend(BEFORE);
}

void Dynos::paintGlass(CRenderContext& ctx, const SP<SPanePlan>& plan, float alpha, const CRegion& where) {
    for (auto* one = plan.get(); one; one = one->next.get())
        lay(ctx, *one, alpha, where);
}

void Dynos::paintCards(CRenderContext& ctx, const SP<SPanePlan>& plan, const SP<ITexture>& surface, const CBox& laid, float alpha, const CRegion& where) {
    if (!plan || !surface || !surface->ok() || surface->m_type == TEXTURE_EXTERNAL || surface->m_opaque || surface->m_transform != HYPRUTILS_TRANSFORM_NORMAL || laid.w < 1 || laid.h < 1)
        return;
    const auto& DATA  = ctx.m_data;
    const bool  WHOLE = DATA.primarySurfaceUVTopLeft == Vector2D(-1, -1);
    const auto  FROM = WHOLE ? Vector2D{} : DATA.primarySurfaceUVTopLeft, STEP = ((WHOLE ? Vector2D{1, 1} : DATA.primarySurfaceUVBottomRight) - FROM) / laid.size(), ZERO = FROM - laid.pos() * STEP;
    SOver       over{.surface = surface, .at = {static_cast<float>(ZERO.x), static_cast<float>(ZERO.y), static_cast<float>(STEP.x), static_cast<float>(STEP.y)}};
    if (const auto& E = DATA.surfaceUVEdges; E.w > 0 && E.h > 0)
        over.limit = {static_cast<float>(E.x), static_cast<float>(E.y), static_cast<float>(E.x + E.w), static_cast<float>(E.y + E.h)};
    for (auto* one = plan.get(); one; one = one->next.get())
        if (one->cards)
            lay(ctx, *one->cards, alpha, where, over, one->pane.get());
    g_pHyprOpenGL->setActiveTexture(GL_TEXTURE0);
}

bool Dynos::layGlass(CRenderContext& ctx, const SP<SPanePlan>& plan, const CBox& window, float alpha) {
    if (!plan)
        return false;
    auto&   data  = ctx.m_data;
    CRegion where = data.damage.copy();
    CBox    whole = window;
    data.renderModif.applyToBox(whole);
    where.intersect(whole).subtract(plan->hidden);
    if (!data.clipBox.empty())
        where.intersect(data.clipBox);
    refreshGlass(ctx, plan);
    const bool MODIF         = std::exchange(data.renderModif.enabled, false); // the pane is where it is on the screen
    paintGlass(ctx, plan, alpha, where);
    data.renderModif.enabled = MODIF;
    g_pHyprOpenGL->disableScissor();
    return true;
}

void Dynos::paintMorph(CRenderContext& ctx, const SMorphed& morph, const SP<SPanePlan>& plan, float alpha, const CRegion& damage) {
    alpha *= morph.glass;
    const CBox BOX = SMorphed::pixels(morph.shape, ctx.m_data.pMonitor->m_scale);
    if (alpha <= 0 || BOX.w < 2 || BOX.h < 2)
        return;
    if (plan) {
        refreshGlass(ctx, plan);
        paintGlass(ctx, plan, alpha, damage);
        return;
    }
    glassBelongsTo(morph.paneOf);
    const float BODY = glassLook().dark ? 0x18 / 255.F : 0xfb / 255.F;
    g_pHyprOpenGL->renderRect(ctx, BOX, CHyprColor(BODY, BODY, BODY, 0.94F * alpha),
                              {.damage = &damage, .round = static_cast<int>(std::lround(morph.radius * ctx.m_data.pMonitor->m_scale)), .roundingPower = static_cast<float>(morph.power)});
}
