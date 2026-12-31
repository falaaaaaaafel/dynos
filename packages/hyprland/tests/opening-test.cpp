// A window that opens, with a title bar that asks for the window's place again at every new size (DecorationPositioner.cpp).
#include "Opening.hpp"
#include <hyprutils/animation/AnimatedVariable.hpp>
#include <hyprutils/animation/AnimationManager.hpp>
#include <hyprutils/math/Vector2D.hpp>
#include <chrono>
#include <cstdio>
#include <thread>

using namespace Hyprutils::Animation;
using Hyprutils::Math::Vector2D;
template <class T>
using SP  = Hyprutils::Memory::CSharedPointer<T>;
using Var = CGenericAnimatedVariable<Vector2D, int>;

class CManager : public CAnimationManager {
  public:
    void scheduleTick() override {}
    void onTicked() override {}
    void tick() {
        for (const auto& each : std::vector(m_vActiveAnimatedVariables)) {
            if (each)
                dynamic_cast<Var*>(each.get())->update();
        }
        tickDone();
    }
};

static int bad = 0;
static void ok(const char* name, bool good) {
    std::printf("%s %s\n", good ? "OK    " : "FAILED", name);
    bad += !good;
}

int main() {
    const Vector2D FULL{288, 130}, SMALL = FULL * 0.8;
    CManager       manager;
    auto           config = Hyprutils::Memory::makeShared<SAnimationPropertyConfig>();
    config->internalBezier = "default", config->internalSpeed = 0.5, config->internalEnabled = 1, config->pValues = config;

    auto window = [&](bool bar) {
        auto size = Hyprutils::Memory::makeShared<Var>();
        size->create(0, &manager, size, FULL);
        size->setConfig(config);
        if (bar)
            size->setUpdateCallback([&, raw = size.get()](auto) { *raw = FULL; });
        return size;
    };
    auto after = [&](const SP<Var>& size) {
        for (int i = 0; i < 40 && size->isBeingAnimated(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            manager.tick();
        }
        return size->value();
    };

    auto old = window(true);
    old->setValueAndWarp(SMALL);
    *old = FULL;
    ok("this is the fault: a warp to the first size leaves such a window there", after(old) == SMALL);
    Dynos::rest(*old);
    ok("rest() gives a window that was left behind its size", old->value() == FULL && !old->isBeingAnimated());

    for (const bool BAR : {false, true}) {
        auto size = window(BAR);
        Dynos::open(*size, SMALL, FULL);
        ok(BAR ? "with a bar: it begins small, and its goal is true" : "it begins small, and its goal is true", size->value() == SMALL && size->goal() == FULL && size->isBeingAnimated());
        ok(BAR ? "with a bar: it gets its full size" : "it gets its full size", after(size) == FULL && !size->isBeingAnimated());
    }
    auto same = window(true);
    Dynos::open(*same, FULL, FULL);
    ok("one that opens at its full size is there at once", same->value() == FULL && after(same) == FULL);
    return bad;
}
