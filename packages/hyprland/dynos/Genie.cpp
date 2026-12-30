#include "Genie.hpp"
#include "Newton.hpp"
#include "Throw.hpp"

#include "../Compositor.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowEffectsController.hpp"
#include "../output/Monitor.hpp"
#include "../render/OpenGL.hpp"
#include "../render/Renderer.hpp"
#include "../render/pass/ClearPassElement.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Dynos;
using namespace Render;

// A row for each few pixels: the sides are curves, and the picture bends with them.
static constexpr size_t ROWS = 48, COLUMNS = 6;
static constexpr double PADDING = 2.0;

static double           part(double progress, double from, double to) {
    const double T = std::clamp((progress - from) / (to - from), 0.0, 1.0);
    return T * T * (3 - 2 * T);
}

static double mix(double a, double b, double t) {
    return a + (b - a) * t;
}

// Falling from rest: the way goes with the square of the time.
static double fallen(double time, double whole) {
    const double T = std::clamp(time / whole, 0.0, 1.0);
    return T * T;
}

SGenieShape::SFall SGenieShape::fall() const {
    const auto   LASTS = [this](double way) { return std::sqrt(2 * std::max(way, 40.0) / pull); };
    const Vector2D WAY = to.middle() - from.middle();
    if (effect != DOCK_EFFECT_GENIE)
        return {.first = LASTS(WAY.size()), .last = LASTS(WAY.size())};
    const bool   UPRIGHT = std::abs(WAY.y) * from.w >= std::abs(WAY.x) * from.h;
    const double SIZE = UPRIGHT ? from.h : from.w, MIDDLE = std::abs(UPRIGHT ? WAY.y : WAY.x), FIRST = LASTS(MIDDLE - SIZE / 2);
    return {.first = FIRST, .delay = FIRST * M_SQRT1_2, .last = LASTS(MIDDLE + SIZE / 2)};
}

Vector2D SGenieShape::point(double u, double v) const {
    const auto   FALL = fall();
    const double TIME = progress * FALL.whole();
    if (effect != DOCK_EFFECT_GENIE) {
        const double T = fallen(TIME, FALL.last);
        return {mix(from.x, to.x, T) + mix(from.w, to.w, T) * u, mix(from.y, to.y, T) + mix(from.h, to.h, T) * v};
    }

    // Towards the Dock is `along`, the other way `across`. The Dock may be on any side.
    const Vector2D WAY      = to.middle() - from.middle();
    const bool     UPRIGHT  = std::abs(WAY.y) * from.w >= std::abs(WAY.x) * from.h;
    const double   A0       = UPRIGHT ? from.y : from.x, A1 = UPRIGHT ? from.y + from.h : from.x + from.w;
    const double   C0       = UPRIGHT ? from.x : from.y, C1 = UPRIGHT ? from.x + from.w : from.y + from.h;
    const double   T0       = UPRIGHT ? to.x : to.y, T1 = UPRIGHT ? to.x + to.w : to.y + to.h;
    const double   GOAL     = UPRIGHT ? to.middle().y : to.middle().x;
    const bool     FORWARDS = UPRIGHT ? WAY.y >= 0 : WAY.x >= 0;
    const double   NEAR = FORWARDS ? A1 : A0, FAR = FORWARDS ? A0 : A1;

    // First the near edge reaches for the Dock and the sides bend, then the rest follows.
    const double   BEND  = part(TIME, 0, FALL.first);
    const double   FIRST = mix(NEAR, GOAL, fallen(TIME, FALL.first)), LAST = mix(FAR, GOAL, fallen(TIME - FALL.delay, FALL.last));
    const double   ALONG = UPRIGHT ? v : u, ACROSS = UPRIGHT ? u : v;
    const double   AT    = mix(FORWARDS ? LAST : FIRST, FORWARDS ? FIRST : LAST, ALONG);

    const double   DEPTH = std::abs(GOAL - FAR) < 1 ? 1 : std::clamp((AT - FAR) / (GOAL - FAR), 0.0, 1.0);
    const double   IN    = BEND * DEPTH * DEPTH * (3 - 2 * DEPTH);
    const double   SIDE  = mix(mix(C0, T0, IN), mix(C1, T1, IN), ACROSS);
    return UPRIGHT ? Vector2D{SIDE, AT} : Vector2D{AT, SIDE};
}

CBox SGenieShape::extents() const {
    Vector2D low = point(0, 0), high = low;
    // The edges are enough: everything else lies between them.
    for (size_t i = 0; i <= ROWS; ++i) {
        const double T = static_cast<double>(i) / ROWS;
        for (const auto& P : {point(0, T), point(1, T), point(T, 0), point(T, 1)}) {
            low  = {std::min(low.x, P.x), std::min(low.y, P.y)};
            high = {std::max(high.x, P.x), std::max(high.y, P.y)};
        }
    }
    return CBox{low, high - low}.expand(PADDING);
}

double SGenieShape::alpha() const {
    return 1 - part(progress, effect == DOCK_EFFECT_GENIE ? 0.88 : 0.6, 1);
}

CGenieTransformer::CGenieTransformer(PHLWINDOWREF window, const CBox& dock, bool into, eDockEffect effect, float seconds, float slower, std::function<void()> then) :
    m_window(window), m_dock(dock), m_into(into), m_effect(effect), m_wanted(seconds), m_slower(slower), m_then(std::move(then)), m_start(std::chrono::steady_clock::now()),
    m_progress(into ? 0 : 1) {
    m_seconds = lasts();
}

double CGenieTransformer::lasts() const {
    const auto WINDOW = m_window.lock();
    return m_slower * (m_wanted > 0 || !WINDOW ? std::max(m_wanted, 0.05F) : shape(CBox{WINDOW->position(Desktop::View::IGeometric::GEOMETRIC_CURRENT), WINDOW->size(Desktop::View::IGeometric::GEOMETRIC_CURRENT)}, false).fall().whole());
}

CGenieTransformer::~CGenieTransformer() = default;

// The boxes Hyprland draws with start at the corner of the monitor, those for damage at that of the desktop.
SGenieShape CGenieTransformer::shape(const CBox& window, bool onMonitor) const {
    SGenieShape shape = {.from = window, .to = m_dock, .progress = m_progress, .effect = m_effect, .pull = 6 * world().g()};
    if (const auto WINDOW = m_window.lock(); onMonitor && WINDOW && WINDOW->m_monitor)
        shape.to.translate(-WINDOW->m_monitor->m_position);
    return shape;
}

SWindowTransformBuffer CGenieTransformer::transform(CRenderContext& ctx, const SWindowTransformBuffer& in, const SWindowTransformContext& context) {
    if (context.standalone || context.renderingSnapshot || !context.monitor || !in.framebuffer || !in.framebuffer->getTexture())
        return in;

    const double SCALE  = context.monitor->m_scale;
    const CBox   CANVAS = pixelBoxForLogical(context.outputBox.copy().expand(1.0 / SCALE), SCALE);
    if (CANVAS.empty())
        return in;

    const auto OUT = g_pHyprRenderer->getWorkBuffer(ctx, CANVAS.size());
    if (!OUT)
        return {.framebuffer = in.framebuffer, .box = in.box, .success = false};

    const auto     SHAPE = shape(context.currentBox, true);
    const Vector2D SIZE  = in.framebuffer->getTexture()->m_size;
    const auto     AT    = [&](size_t column, size_t row) -> SMeshRenderVertex {
        const double   U = static_cast<double>(column) / COLUMNS, V = static_cast<double>(row) / ROWS;
        const Vector2D TO   = SHAPE.point(U, V) * SCALE - CANVAS.pos();
        const Vector2D FROM = (context.currentBox.pos() + context.currentBox.size() * Vector2D{U, V}) * SCALE - in.box.pos();
        return {.x = static_cast<float>(TO.x / CANVAS.w), .y = static_cast<float>(TO.y / CANVAS.h), .u = static_cast<float>(FROM.x / SIZE.x), .v = static_cast<float>(FROM.y / SIZE.y)};
    };
    std::vector<SMeshRenderVertex> net;
    net.reserve(ROWS * COLUMNS * 6);
    for (size_t y = 0; y < ROWS; ++y) {
        for (size_t x = 0; x < COLUMNS; ++x) {
            for (const auto& [i, j] : {std::pair{x, y}, {x, y + 1}, {x + 1, y}, {x + 1, y}, {x, y + 1}, {x + 1, y + 1}})
                net.emplace_back(AT(i, j));
        }
    }

    GL::CFramebufferBindingGuard bindings{g_pHyprRenderer->glBackend()};
    auto                         state      = ctx.saveDrawState();
    auto&                        renderData = ctx.m_data;
    g_pHyprRenderer->bindFB(ctx, OUT);
    renderData.damage = CRegion{0, 0, static_cast<int>(CANVAS.w), static_cast<int>(CANVAS.h)};
    renderData.fbSize = CANVAS.size();
    g_pHyprRenderer->setProjectionType(ctx, RPT_EXPORT);
    g_pHyprRenderer->draw(ctx, CClearPassElement::SClearData{CHyprColor(0, 0, 0, 0)});
    GL::g_pHyprOpenGL->renderTextureMesh(ctx, in.framebuffer->getTexture(), CBox{0, 0, CANVAS.w, CANVAS.h}, net,
                                         GL::CHyprOpenGLImpl::STextureRenderData{
                                             .damage        = &renderData.damage,
                                             .a             = static_cast<float>(SHAPE.alpha()),
                                             .allowCustomUV = true,
                                         });
    return {.framebuffer = OUT, .box = CANVAS};
}

int CGenieTransformer::priority() const {
    return 100; // the last word on where the window is
}

bool CGenieTransformer::active() const {
    return true; // until it is taken out: a window that is there must not show where it was
}

CBox CGenieTransformer::transformedExtents(const CBox& currentBox) const {
    return shape(currentBox, true).extents();
}

CBox CGenieTransformer::transformBoxForDamage(const CBox& currentBox) const {
    return shape(currentBox, false).extents();
}

CBox CGenieTransformer::sourceBoxForOutput(const CBox&, const CBox& inputBox) const {
    return inputBox;
}

void CGenieTransformer::damage() const {
    if (const auto WINDOW = m_window.lock(); WINDOW)
        g_pHyprRenderer->damageWindow(WINDOW);
}

void CGenieTransformer::turn(const CBox& dock, bool into, std::function<void()> then) {
    m_dock           = dock;
    m_into           = into;
    m_then           = std::move(then);
    m_done           = false;
    m_seconds        = lasts();
    m_start          = std::chrono::steady_clock::now() - std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>((into ? m_progress : 1 - m_progress) * m_seconds));
}

// The shape only changes here, so what is damaged is what is drawn: where it was and where it is.
bool CGenieTransformer::tick() {
    if (m_done)
        return false;
    const double PASSED = std::clamp(std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start).count() / m_seconds, 0.0, 1.0);
    damage();
    m_progress = m_into ? PASSED : 1 - PASSED;
    m_done     = PASSED >= 1;
    damage();
    if (const auto WINDOW = m_window.lock(); WINDOW && WINDOW->m_monitor)
        WINDOW->m_monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
    return !m_done;
}

void CGenieTransformer::finish() {
    if (const auto THEN = std::exchange(m_then, nullptr); THEN)
        THEN();
}
