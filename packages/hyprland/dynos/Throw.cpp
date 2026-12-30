#include "Throw.hpp"
#include "Part.hpp"

#include "../Compositor.hpp"
#include "../animation/AnimationManager.hpp"
#include "../config/ConfigValue.hpp"
#include "../config/shared/animation/AnimationTree.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowEffectsController.hpp"
#include "../layout/LayoutManager.hpp"
#include "../layout/target/WindowTarget.hpp"
#include "../managers/fullscreen/FullscreenController.hpp"
#include "../managers/input/InputManager.hpp"
#include "../output/Monitor.hpp"
#include "../render/Renderer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <format>
#include <optional>
#include <unordered_map>
#include <vector>

using namespace Dynos;
using Clock = std::chrono::steady_clock;

static constexpr double SLOWEST  = 450;  // px/s: slower than this is putting a window down, not throwing it
static constexpr double FASTEST  = 9000;
static constexpr double WATCHED  = 0.09; // s of the movement of the hand that count
static constexpr double RESTING  = 0.05; // s without movement before letting go: it was put down
static constexpr int    SIZES    = 10;   // steps of the size of a window for its spring
static constexpr double SMALLEST = 160, STEP = 1.32;

namespace {
    struct SSample {
        Vector2D at;
        double   time = 0;
    };

    struct SSliding {
        PHLWINDOWREF      window;
        Vector2D          from, way; // from here, in this direction (length 1)
        Newton::SSlide    slide;
        Clock::time_point start;
        Vector2D          set; // where it was put last: elsewhere means that somebody else has moved it
    };

    Newton::SWorld        g_world;
    PHLWINDOWREF          g_held;
    std::deque<SSample>   g_samples;
    std::optional<Vector2D> g_told; // the speed, when the hand itself knows it
    std::vector<SSliding> g_sliding;

    double                seconds(Clock::time_point time = Clock::now()) {
        return std::chrono::duration<double>(time.time_since_epoch()).count();
    }
}

Newton::SWorld& Dynos::world() {
    return g_world;
}

// ---- the hand ------------------------------------------------------------------
void Dynos::stopSlide(PHLWINDOW window) {
    std::erase_if(g_sliding, [&](const auto& each) { return each.window.lock() == window; });
}

void Dynos::windowGrabbed(PHLWINDOW window) {
    g_held = window;
    g_samples.clear();
    g_told.reset();
    stopSlide(window); // caught
}

void Dynos::windowDragged(PHLWINDOW window) {
    if (!window || g_held.lock() != window)
        return;
    const double NOW = seconds();
    g_samples.push_back({window->windowTarget()->position().pos(), NOW});
    while (g_samples.size() > 2 && NOW - g_samples.front().time > WATCHED)
        g_samples.pop_front();
    carried(window, g_pInputManager->getMouseCoordsInternal());
}

// The straight line that fits the last movements best (least squares) says how fast the hand was.
static Vector2D speedOfHand() {
    if (g_samples.size() < 3 || seconds() - g_samples.back().time > RESTING)
        return {};
    double   time = 0;
    Vector2D at;
    for (const auto& each : g_samples) {
        time += each.time / g_samples.size();
        at = at + each.at / static_cast<double>(g_samples.size());
    }
    double   spread = 0;
    Vector2D both;
    for (const auto& each : g_samples) {
        spread += (each.time - time) * (each.time - time);
        both = both + (each.at - at) * (each.time - time);
    }
    return spread < 1e-6 ? Vector2D{} : both / spread;
}

void Dynos::windowThrown(const Vector2D& speed) {
    g_told = speed;
}

void Dynos::windowReleased(PHLWINDOW window) {
    const bool SAME = window && g_held.lock() == window;
    g_held.reset();
    const bool PLACED = putDown(window); // at an edge of the screen: it goes there and not on
    const auto SPEED  = SAME && !PLACED ? g_told.value_or(speedOfHand()) : Vector2D{};
    g_samples.clear();
    g_told.reset();
    if (SPEED.size() >= SLOWEST)
        slide(window, SPEED * std::min(1.0, FASTEST / SPEED.size()));
}

// ---- sliding and bouncing --------------------------------------------------------
static bool maySlide(PHLWINDOW window) {
    static auto ANIMATIONS = CConfigValue<Config::INTEGER>("animations:enabled");
    return *ANIMATIONS && g_world.amount > 0 && validMapped(window) && window->isFloating() && window->m_monitor && !Fullscreen::controller()->isFullscreen(window);
}

static void place(SSliding& each, PHLWINDOW window, const Vector2D& at) {
    const auto TARGET = window->windowTarget();
    const auto BEFORE = window->getFullWindowBoundingBox();
    TARGET->damageEntire();
    TARGET->setPositionGlobal(CBox{at.round(), TARGET->position().size()});
    TARGET->warpPositionSize();
    TARGET->damageEntire();
    each.set = TARGET->position().pos();
    window->effects().onPositionUpdate(BEFORE, window->getFullWindowBoundingBox(), Desktop::View::WINDOW_UPDATE_MOUSE);
}

void Dynos::slide(PHLWINDOW window, const Vector2D& speed) {
    if (!maySlide(window) || speed.size() < 1)
        return;
    stopSlide(window);
    const auto AT = window->windowTarget()->position().pos();
    g_sliding.push_back({.window = window, .from = AT, .way = speed / speed.size(), .slide = Newton::slideOf(g_world, speed.size() * g_world.amount), .start = Clock::now(), .set = AT});
    if (Animation::mgr())
        Animation::mgr()->requestTick();
}

// Where the corner of the window may be. A side that is already outside is left alone, as on a Mac.
struct SRoom {
    double x0 = -1e9, x1 = 1e9, y0 = -1e9, y1 = 1e9;
};
static SRoom roomFor(PHLWINDOW window, const Vector2D& from) {
    const auto     AREA = window->m_monitor->logicalBoxMinusReserved();
    const Vector2D SIZE = window->windowTarget()->position().size();
    SRoom          room;
    if (from.x >= AREA.x - 1)
        room.x0 = AREA.x;
    if (from.x + SIZE.x <= AREA.x + AREA.w + 1)
        room.x1 = AREA.x + AREA.w - SIZE.x;
    if (from.y + SIZE.y <= AREA.y + AREA.h + 1)
        room.y1 = AREA.y + AREA.h - SIZE.y;
    room.y0 = std::min(AREA.y, from.y); // its title bar never goes out of reach
    return room;
}

// False when it has come to rest.
static bool advance(SSliding& each, PHLWINDOW window, Clock::time_point now) {
    // Several bounces may lie between two frames.
    for (int bounce = 0; bounce < 8; ++bounce) {
        const double T    = std::chrono::duration<double>(now - each.start).count();
        const auto   ROOM = roomFor(window, each.from);
        const auto   AT   = [&](double t) { return each.from + each.way * each.slide.at(t).x; };
        const auto   OUT  = [&](const Vector2D& at) { return at.x < ROOM.x0 - 1e-6 || at.x > ROOM.x1 + 1e-6 || at.y < ROOM.y0 - 1e-6 || at.y > ROOM.y1 + 1e-6; };
        if (!OUT(AT(T))) {
            place(each, window, AT(T));
            return T < each.slide.ends();
        }
        // The moment of the impact, to a millionth of the way.
        double before = 0, after = T;
        for (int i = 0; i < 40; ++i) {
            const double MIDDLE = (before + after) / 2;
            (OUT(AT(MIDDLE)) ? after : before) = MIDDLE;
        }
        const Vector2D HIT   = AT(before), BEYOND = AT(after);
        Vector2D       speed = each.way * each.slide.at(before).v;
        const bool     WALL  = BEYOND.x < ROOM.x0 || BEYOND.x > ROOM.x1;
        double&        into = WALL ? speed.x : speed.y, &along = WALL ? speed.y : speed.x;
        // Newton's law of impact, and the friction of the edge while it is pressed against it.
        const double RUB = g_world.friction * (1 + g_world.restitution) * std::abs(into);
        into             = -into * g_world.restitution;
        along            = std::copysign(std::max(0.0, std::abs(along) - RUB), along);
        each.from        = HIT;
        each.start += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(before));
        const double SPEED = speed.size();
        if (SPEED < 12) {
            place(each, window, HIT);
            return false;
        }
        each.way   = speed / SPEED;
        each.slide = Newton::slideOf(g_world, SPEED);
    }
    place(each, window, each.from);
    return false;
}

void Dynos::tickSlides() {
    if (g_sliding.empty())
        return;
    const auto NOW = Clock::now();
    std::erase_if(g_sliding, [&](auto& each) {
        const auto WINDOW = each.window.lock();
        if (!maySlide(WINDOW) || WINDOW->windowTarget()->position().pos().distance(each.set) > 1.5)
            return true;
        if (advance(each, WINDOW, NOW)) {
            WINDOW->m_monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
            return false;
        }
        g_layoutManager->setTargetGeom(WINDOW->windowTarget()->position(), WINDOW->windowTarget()); // Hyprland remembers this one
        return true;
    });
    if (!g_sliding.empty() && Animation::mgr())
        Animation::mgr()->requestTick();
}

void Dynos::stopSlides() {
    g_sliding.clear();
    g_samples.clear();
    g_held.reset();
}

// ---- springs -------------------------------------------------------------------
static int stepOf(const Vector2D& size) {
    return std::clamp(static_cast<int>(std::lround(std::log(std::sqrt(std::max(1.0, size.x * size.y)) / SMALLEST) / std::log(STEP))), 0, SIZES - 1);
}

static std::string springName(int step) {
    return std::format("newton{}", step);
}

void Dynos::makeSprings() {
    if (!Animation::mgr())
        return;
    for (int i = 0; i < SIZES; ++i) {
        const double SIZE   = SMALLEST * std::pow(STEP, i);
        const auto   SPRING = Newton::springOf(g_world, SIZE, Newton::GLASS);
        const double MASS   = Newton::massOf(SIZE, SIZE);
        Animation::mgr()->addSpringWithName(springName(i),
                                            {.stiffness       = static_cast<float>(MASS * SPRING.omega * SPRING.omega),
                                             .damping         = static_cast<float>(2 * SPRING.zeta * MASS * SPRING.omega),
                                             .mass            = static_cast<float>(MASS),
                                             .valueEpsilon    = 0.0008F,
                                             .velocityEpsilon = 0.008F});
    }
}

SP<Hyprutils::Animation::SAnimationPropertyConfig> Dynos::springFor(const std::string& name, const Vector2D& size) {
    const auto BASE = Config::animationTree()->getAnimationPropertyConfig(name);
    const auto NOW  = BASE ? BASE->pValues.lock() : nullptr;
    // Only where the settings ask for Newton: `hl.animation({ leaf = "windowsIn", spring = "newton" })`.
    if (!NOW || NOW->internalBezier != "spring:newton" || !Animation::mgr()->springExists(springName(0)))
        return BASE;
    static std::unordered_map<std::string, SP<Hyprutils::Animation::SAnimationPropertyConfig>> made;
    const int                                                                                   STEP_ = stepOf(size);
    auto&                                                                                       ours  = made[name + std::to_string(STEP_)];
    if (!ours)
        ours = makeShared<Hyprutils::Animation::SAnimationPropertyConfig>();
    ours->overridden      = true;
    ours->internalBezier  = "spring:" + springName(STEP_);
    ours->internalStyle   = NOW->internalStyle;
    ours->internalSpeed   = NOW->internalSpeed;
    ours->internalEnabled = NOW->internalEnabled;
    ours->pValues         = ours;
    return ours;
}
