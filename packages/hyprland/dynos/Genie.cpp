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

#include <GLES2/gl2ext.h>
#include <drm_fourcc.h>

using namespace Dynos;
using namespace Render;

// A row for each few pixels: the sides are curves, and the picture bends with them.
static constexpr size_t ROWS = 48, COLUMNS = 12;
static constexpr double PADDING = 2.0;

static double           part(double progress, double from, double to) {
    const double T = std::clamp((progress - from) / (to - from), 0.0, 1.0);
    return T * T * (3 - 2 * T);
}

static double mix(double a, double b, double t) {
    return a + (b - a) * t;
}

Vector2D SGenieShape::point(double u, double v) const {
    if (effect != DOCK_EFFECT_GENIE) {
        const double T = part(progress, 0, 1);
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

    // First the near edge reaches for the Dock and the sides bend, then the rest follows. Both set off and arrive softly: a thing that is
    // fastest at its end jumps from picture to picture there.
    const double   BEND  = part(progress, 0, 0.55);
    const double   FIRST = mix(NEAR, GOAL, part(progress, 0, 0.6)), LAST = mix(FAR, GOAL, part(progress, 0.26, 1));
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

// ---- the photograph ------------------------------------------------------------------
static Picture empty(const Vector2D& size, DRMFormat format) {
    auto picture = makeShared<GL::CGLFramebuffer>("window on its way");
    return size.x >= 1 && size.y >= 1 && picture->alloc(static_cast<int>(size.x), static_cast<int>(size.y), format) ? picture : nullptr;
}

static void copy(GLuint from, const CBox& part, const Picture& to, const CBox& into, GLenum filter = GL_NEAREST) {
    auto&                        gl = *GL::g_pHyprOpenGL;
    GL::CFramebufferBindingGuard bindings{g_pHyprRenderer->glBackend()};
    const auto                   SCISSOR = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    gl.bindFramebuffer(GL_READ_FRAMEBUFFER, from);
    gl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, to->getFBID());
    glBlitFramebuffer(part.x, part.y, part.x + part.w, part.y + part.h, into.x, into.y, into.x + into.w, into.y + into.h, GL_COLOR_BUFFER_BIT, filter);
    if (SCISSOR)
        glEnable(GL_SCISSOR_TEST);
}

std::optional<CBox> CPhotograph::boundingBox(CRenderContext& ctx) {
    return m_body.box.copy().scale(1.0 / ctx.m_data.pMonitor->m_scale);
}

std::vector<UP<IPassElement>> CPhotograph::draw(CRenderContext& ctx) {
    const auto THEN   = std::exchange(m_then, nullptr);
    const auto SCREEN = dynamicPointerCast<GL::CGLFramebuffer>(ctx.m_data.currentFB);
    if (!THEN)
        return {};
    // What hangs over the edge of the screen is not there to be taken: the rest of the picture stays empty.
    const CBox SEEN = SCREEN ? m_body.box.intersection(CBox{Vector2D{}, SCREEN->m_size}) : CBox{};
    Picture    picture;
    if (!SEEN.empty() && ctx.m_data.renderModif.modifs.empty() && ctx.m_data.pMonitor->m_transform == WL_OUTPUT_TRANSFORM_NORMAL)
        picture = empty(m_body.box.size(), DRM_FORMAT_XRGB8888);
    if (picture) {
        picture->setImageDescription(SCREEN->imageDescription());
        copy(SCREEN->getFBID(), SEEN, picture, SEEN.copy().translate(-m_body.box.pos()));
    }
    THEN(picture);
    return {};
}

CGenieTransformer::CGenieTransformer(PHLWINDOWREF window, const CBox& dock, bool into, eDockEffect effect, float seconds, float slower, std::function<void()> then, Picture seen) :
    m_window(window), m_dock(dock), m_into(into), m_effect(effect), m_wanted(seconds), m_slower(slower), m_then(std::move(then)), m_seen(std::move(seen)), m_progress(into ? 0 : 1) {
    m_seconds = lasts();
}

// Half a second at the usual tempo, whatever the way: a longer one is a quicker one.
double CGenieTransformer::lasts() const {
    return m_slower * (m_wanted > 0 ? std::max(m_wanted, 0.05F) : std::clamp(0.8 / world().tempo, 0.25, 1.0));
}

CGenieTransformer::~CGenieTransformer() = default;

// The boxes Hyprland draws with start at the corner of the monitor, those for damage at that of the desktop.
SGenieShape CGenieTransformer::shape(const CBox& window, bool onMonitor) const {
    SGenieShape shape = {.from = window, .to = m_dock, .progress = m_progress, .effect = m_effect};
    if (const auto WINDOW = m_window.lock(); onMonitor && WINDOW && WINDOW->m_monitor)
        shape.to.translate(-WINDOW->m_monitor->m_position);
    return shape;
}

std::vector<SMeshRenderVertex> CGenieTransformer::net(const SGenieShape& shape, const CBox& canvas, const CBox& window, double scale) const {
    const CBox FROM = window.copy().scale(scale);
    const auto AT   = [&](size_t column, size_t row) -> SMeshRenderVertex {
        const double   U = static_cast<double>(column) / COLUMNS, V = static_cast<double>(row) / ROWS;
        const Vector2D TO = shape.point(U, V) * scale - canvas.pos(), IN = FROM.pos() + FROM.size() * Vector2D{U, V} - m_photographed.pos();
        return {.x = static_cast<float>(TO.x / canvas.w), .y = static_cast<float>(TO.y / canvas.h), .u = static_cast<float>(IN.x / m_photographed.w), .v = static_cast<float>(IN.y / m_photographed.h)};
    };
    std::vector<SMeshRenderVertex> net;
    net.reserve(ROWS * COLUMNS * 6);
    for (size_t y = 0; y < ROWS; ++y)
        for (size_t x = 0; x < COLUMNS; ++x)
            for (const auto& [i, j] : {std::pair{x, y}, {x, y + 1}, {x + 1, y}, {x + 1, y}, {x, y + 1}, {x + 1, y + 1}})
                net.emplace_back(AT(i, j));
    return net;
}

// The picture of all of it: the shadow from the window alone, and what was seen on the screen in its place. When it comes back out of the
// Dock nobody has seen it yet: then the tiny picture of its last time lies under it where it has glass, or the colour of the glass.
void CGenieTransformer::take(CRenderContext& ctx, const SWindowTransformBuffer& in) {
    const auto FROM    = dynamicPointerCast<GL::CGLFramebuffer>(in.framebuffer);
    const auto PICTURE = FROM ? empty(in.box.size(), DRM_FORMAT_ARGB8888) : nullptr;
    if (!PICTURE)
        return;
    PICTURE->setImageDescription(FROM->imageDescription());
    const CRegion ALL{0, 0, static_cast<int>(in.box.w), static_cast<int>(in.box.h)};
    const CBox    BODY = m_body.box.copy().translate(-in.box.pos());
    {
        GL::CFramebufferBindingGuard bindings{g_pHyprRenderer->glBackend()};
        auto                         state = ctx.saveDrawState();
        g_pHyprRenderer->bindFB(ctx, PICTURE);
        ctx.m_data.damage = ALL;
        ctx.m_data.fbSize = in.box.size();
        g_pHyprRenderer->setProjectionType(ctx, RPT_EXPORT);
        g_pHyprRenderer->draw(ctx, CClearPassElement::SClearData{CHyprColor(0, 0, 0, 0)});
        const auto OVER  = GL::CHyprOpenGLImpl::STextureRenderData{.damage = &ALL, .a = 1.F};
        const auto ROUND = GL::CHyprOpenGLImpl::STextureRenderData{.damage = &ALL, .a = 1.F, .round = static_cast<int>(m_body.round), .roundingPower = m_body.power};
        if (m_seen) {
            GL::g_pHyprOpenGL->renderTexture(ctx, in.framebuffer->getTexture(), {{}, in.box.size()}, OVER);
            auto seen       = ROUND;
            seen.clipRegion = CRegion{m_body.box.intersection(CBox{Vector2D{}, ctx.m_data.pMonitor->m_transformedSize}).translate(-in.box.pos())};
            GL::g_pHyprOpenGL->renderTexture(ctx, m_seen->getTexture(), BODY, seen);
        } else {
            if (m_memory)
                GL::g_pHyprOpenGL->renderTexture(ctx, m_memory->getTexture(), BODY, ROUND);
            GL::g_pHyprOpenGL->renderTexture(ctx, in.framebuffer->getTexture(), {{}, in.box.size()}, OVER);
        }
    }
    // It gets as small as an icon: without smaller pictures of it every letter would flicker on the way.
    const auto TEXTURE = PICTURE->getTexture();
    TEXTURE->bind();
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, 8.F);
    TEXTURE->unbind();
    TEXTURE->minFilter = GL_LINEAR_MIPMAP_LINEAR;
    if (m_seen) {
        constexpr double TINY = 64; // so small that no letter of it is left: only how light the glass was
        if (const auto SMALL = empty((m_body.box.size() / TINY + Vector2D{1, 1}).floor(), DRM_FORMAT_XRGB8888); SMALL) {
            SMALL->setImageDescription(FROM->imageDescription());
            GLuint level = 0;
            glGenFramebuffers(1, &level);
            {
                GL::CFramebufferBindingGuard bindings{g_pHyprRenderer->glBackend()};
                GL::g_pHyprOpenGL->bindFramebuffer(GL_READ_FRAMEBUFFER, level);
                glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, TEXTURE->m_texID, 6);
                if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
                    copy(level, BODY.copy().scale(1 / TINY).round(), SMALL, {{}, SMALL->m_size}, GL_LINEAR);
                    m_memory = SMALL;
                }
            }
            glDeleteFramebuffers(1, &level);
        }
        m_seen.reset();
    }
    m_photographed = in.box;
    m_picture      = PICTURE;
}

SWindowTransformBuffer CGenieTransformer::transform(CRenderContext& ctx, const SWindowTransformBuffer& in, const SWindowTransformContext& context) {
    if (context.standalone || context.renderingSnapshot || !context.monitor || !in.framebuffer || !in.framebuffer->getTexture())
        return in;

    const double SCALE  = context.monitor->m_scale;
    const CBox   CANVAS = pixelBoxForLogical(context.outputBox.copy().expand(1.0 / SCALE), SCALE);
    if (CANVAS.empty())
        return in;

    take(ctx, in);
    const auto OUT = m_picture ? g_pHyprRenderer->getWorkBuffer(ctx, CANVAS.size()) : nullptr;
    if (!OUT)
        return {.framebuffer = in.framebuffer, .box = in.box, .success = false};

    const auto                   SHAPE = shape(context.currentBox, true);
    const auto                   NET   = net(SHAPE, CANVAS, context.currentBox, SCALE);
    GL::CFramebufferBindingGuard bindings{g_pHyprRenderer->glBackend()};
    auto                         state      = ctx.saveDrawState();
    auto&                        renderData = ctx.m_data;
    g_pHyprRenderer->bindFB(ctx, OUT);
    renderData.damage = CRegion{0, 0, static_cast<int>(CANVAS.w), static_cast<int>(CANVAS.h)};
    renderData.fbSize = CANVAS.size();
    g_pHyprRenderer->setProjectionType(ctx, RPT_EXPORT);
    g_pHyprRenderer->draw(ctx, CClearPassElement::SClearData{CHyprColor(0, 0, 0, 0)});
    GL::g_pHyprOpenGL->renderTextureMesh(ctx, m_picture->getTexture(), CBox{0, 0, CANVAS.w, CANVAS.h}, NET,
                                         GL::CHyprOpenGLImpl::STextureRenderData{.damage = &renderData.damage, .a = static_cast<float>(SHAPE.alpha()), .allowCustomUV = true});
    return {.framebuffer = OUT, .box = CANVAS};
}

void CGenieTransformer::draw(CRenderContext& ctx, const CBox& window, const CRegion& damage) {
    const double  SCALE  = ctx.m_data.pMonitor->m_scale;
    const auto    SHAPE  = shape(window, true);
    const CBox    SCREEN = {{}, ctx.m_data.pMonitor->m_transformedSize};
    const CRegion WHERE  = damage.copy().intersect(SHAPE.extents().scale(SCALE).expand(2).round());
    if (WHERE.empty())
        return;
    GL::g_pHyprOpenGL->renderTextureMesh(ctx, m_picture->getTexture(), SCREEN, net(SHAPE, SCREEN, window, SCALE),
                                         GL::CHyprOpenGLImpl::STextureRenderData{.damage = &WHERE, .a = static_cast<float>(SHAPE.alpha()), .allowCustomUV = true});
    GL::g_pHyprOpenGL->disableScissor();
}

bool CGenieTransformer::ready() const {
    return !!m_picture;
}

void CGenieTransformer::setBody(const SBody& body) {
    m_body = body;
}

void CGenieTransformer::remember(Picture memory) {
    m_memory = std::move(memory);
}

Picture CGenieTransformer::memory() const {
    return m_memory;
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
    m_dock    = dock;
    m_into    = into;
    m_then    = std::move(then);
    m_done    = false;
    m_seconds = lasts();
    m_gone    = (into ? m_progress : 1 - m_progress) * m_seconds;
    m_start.reset();
}

// The shape only changes here, so what is damaged is what is drawn: where it was and where it is. Time goes in whole pictures of the
// screen: this is called a little earlier or later each time, and a shape that follows that trembles.
bool CGenieTransformer::tick() {
    if (m_done)
        return false;
    const auto   WINDOW  = m_window.lock();
    const auto   MONITOR = WINDOW ? WINDOW->m_monitor.lock() : nullptr;
    const double PICTURE = MONITOR && MONITOR->m_refreshRate > 1 ? 1 / MONITOR->m_refreshRate : 1 / 60.0;
    const auto   NOW     = std::chrono::steady_clock::now();
    damage();
    if (m_picture || m_gone > 0) { // the first one is where it was, and is drawn for as long as it takes
        if (!m_start)
            m_start = NOW;
        const double SINCE  = std::round(std::chrono::duration<double>(NOW - *m_start).count() / PICTURE) * PICTURE;
        const double PASSED = std::clamp((m_gone + SINCE) / m_seconds, 0.0, 1.0);
        m_progress = m_into ? PASSED : 1 - PASSED;
        m_done     = PASSED >= 1;
        damage();
    } else if (++m_waited > 30) // it is not drawn at all: behind others, or the screen is off
        m_done = true;
    if (MONITOR)
        MONITOR->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
    return !m_done;
}

void CGenieTransformer::finish() {
    if (const auto THEN = std::exchange(m_then, nullptr); THEN)
        THEN();
}
