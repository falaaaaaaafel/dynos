#include "Hand.hpp"
#include "Fingers.hpp"
#include "Throw.hpp"

#include "../config/ConfigValue.hpp"
#include "../desktop/state/ViewState.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowPresentation.hpp"
#include "../devices/IPointer.hpp"
#include "../event/EventBus.hpp"
#include "../helpers/time/Time.hpp"
#include "../layout/LayoutManager.hpp"
#include "../layout/supplementary/DragController.hpp"
#include "../managers/SeatManager.hpp"
#include "../managers/eventLoop/EventLoopManager.hpp"
#include "../managers/eventLoop/EventLoopTimer.hpp"
#include "../managers/input/InputManager.hpp"
#include "../pointer/PointerManager.hpp"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

using namespace Dynos;

static constexpr double   SLACK = 6; // px
static constexpr uint32_t SHIFT = 1 << 0, CTRL = 1 << 2, ALT = 1 << 3, SUPER = 1 << 6;

namespace {
    struct SHandState {
        CFingers                         fingers;
        SP<CEventLoopTimer>              back; // are the fingers back in time?
        bool                             ours = false; // what happens now comes from the three fingers
        bool                             command = false; // the button went down with Command, and nothing has moved since
        Vector2D                         at;           // of the pointer: then,
        Vector2D                         left;         // and when the three fingers were lifted
        std::vector<CHyprSignalListener> listeners;
    };
    UP<SHandState> g_hand;
}

static SP<IPointer> trackpad() {
    const auto& all = g_pInputManager->m_pointers;
    const auto  IT  = std::ranges::find_if(all, [](const auto& each) { return each && each->m_isTouchpad; });
    return IT == all.end() ? nullptr : *IT;
}

static void button(bool down) {
    g_hand->ours = true;
    g_pInputManager->onMouseButton({.timeMs = static_cast<uint32_t>(Time::millis(Time::steadyNow())), .button = BTN_LEFT, .state = down ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED, .mouse = true},
                                   trackpad());
    g_pSeatManager->sendPointerFrame();
    g_hand->ours = false;
}

static void move(Vector2D way) {
    static auto THRESHOLD = CConfigValue<Config::INTEGER>("binds:drag_threshold");
    const auto  STEP      = [](const Vector2D& by) {
        g_pInputManager->onMouseMoved({.timeMs = static_cast<uint32_t>(Time::millis(Time::steadyNow())), .delta = by, .unaccel = by, .mouse = true, .device = trackpad()});
    };
    g_hand->ours = true;
    // A window begins to follow where the pointer is once it has gone further than the threshold. A flick may be one single
    // step: only as much of it as the threshold needs is lost.
    const auto& DRAG = g_layoutManager->dragController();
    if (const double FIRST = *THRESHOLD + 1.0; DRAG->target() && !DRAG->dragThresholdReached() && way.size() > FIRST) {
        const auto BEGIN = way * (FIRST / way.size());
        STEP(BEGIN);
        way = way - BEGIN;
    }
    STEP(way);
    g_hand->ours = false;
}

// Command and the button move a window. When nothing has moved it was a click, and that is for the app: it selects one
// more file, or opens a link in a new tab. The app has the keyboard by now and knows Command as its Control (KeyMap.hpp).
static void click() {
    g_pInputManager->simulateMouseMovement();
    const auto TIME = static_cast<uint32_t>(Time::millis(Time::steadyNow()));
    const auto AT   = g_pInputManager->getMouseCoordsInternal();
    const auto OVER = Desktop::viewState()->hitTest().windowAt(AT, Desktop::View::ALLOW_FLOATING | Desktop::View::RESERVED_EXTENTS | Desktop::View::INPUT_EXTENTS);
    for (const auto STATE : {WL_POINTER_BUTTON_STATE_PRESSED, WL_POINTER_BUTTON_STATE_RELEASED}) {
        if (OVER && OVER->presentation().checkInputOnDecorations(INPUT_TYPE_BUTTON, AT, IPointer::SButtonEvent{.timeMs = TIME, .button = BTN_LEFT, .state = STATE, .mouse = true}))
            continue; // on the bar that the compositor draws
        g_pSeatManager->sendPointerButton(TIME, BTN_LEFT, STATE);
        g_pSeatManager->sendPointerFrame();
    }
}

static double farFromPress() {
    return g_hand->at.distance(Pointer::mgr()->untransformedPosition());
}

void Dynos::startHand() {
    g_hand = makeUnique<SHandState>(SHandState{
        .fingers = CFingers({.press   = [] { button(true); },
                             .release = [] { button(false); },
                             .move    = [](double x, double y) { move({x, y}); },
                             .wait =
                                 [](double seconds) {
                                     g_hand->left = g_pInputManager->getMouseCoordsInternal();
                                     if (g_hand->back)
                                         g_hand->back->updateTimeout(seconds > 0 ? std::optional{std::chrono::milliseconds(std::lround(seconds * 1000))} : std::nullopt);
                                 },
                             .window = [] { return !!g_layoutManager->dragController()->target(); },
                             .thrown = [](double x, double y) { windowThrown({x, y}); }}),
    });
    g_hand->back = makeShared<CEventLoopTimer>(std::nullopt, [](SP<CEventLoopTimer>, void*) { g_hand->fingers.waited(); }, nullptr);
    g_pEventLoopManager->addTimer(g_hand->back);

    auto&      events = Event::bus()->m_events;
    const auto LISTEN = [](auto&& listener) { g_hand->listeners.push_back(std::move(listener)); };

    // Swipes, and what libinput takes for a pinch because the fingers came closer to each other on the way
    const auto BEGIN = [](const auto& event, Event::SCallbackInfo& info) {
        static auto HOLD = CConfigValue<Config::INTEGER>("input:touchpad:drag_3fg");
        g_hand->fingers.hold(*HOLD ? static_cast<int>(*HOLD) + 2 : 0);
        info.cancelled |= g_hand->fingers.begin(static_cast<int>(event.fingers), event.timeMs / 1000.0);
    };
    const auto UPDATE = [](const auto& event, Event::SCallbackInfo& info) { info.cancelled |= g_hand->fingers.update(event.delta.x, event.delta.y, event.timeMs / 1000.0); };
    const auto END    = [](const auto& event, Event::SCallbackInfo& info) { info.cancelled |= g_hand->fingers.end(event.timeMs / 1000.0, event.cancelled); };
    LISTEN(events.gesture.swipe.begin.listen([BEGIN](const IPointer::SSwipeBeginEvent& e, Event::SCallbackInfo& i) { BEGIN(e, i); }));
    LISTEN(events.gesture.swipe.update.listen([UPDATE](const IPointer::SSwipeUpdateEvent& e, Event::SCallbackInfo& i) { UPDATE(e, i); }));
    LISTEN(events.gesture.swipe.end.listen([END](const IPointer::SSwipeEndEvent& e, Event::SCallbackInfo& i) { END(e, i); }));
    LISTEN(events.gesture.pinch.begin.listen([BEGIN](const IPointer::SPinchBeginEvent& e, Event::SCallbackInfo& i) { BEGIN(e, i); }));
    LISTEN(events.gesture.pinch.update.listen([UPDATE](const IPointer::SPinchUpdateEvent& e, Event::SCallbackInfo& i) { UPDATE(e, i); }));
    LISTEN(events.gesture.pinch.end.listen([END](const IPointer::SPinchEndEvent& e, Event::SCallbackInfo& i) { END(e, i); }));

    LISTEN(events.input.mouse.axis.listen([](const IPointer::SAxisEvent&, Event::SCallbackInfo&) { g_hand->fingers.other(); }));
    LISTEN(events.input.mouse.move.listen([](const Vector2D& pointer, Event::SCallbackInfo&) {
        // The first of three fingers that come back may push the pointer a little.
        if (!g_hand->ours && pointer.distance(g_hand->left) > SLACK)
            g_hand->fingers.other();
    }));
    LISTEN(events.input.mouse.button.listen([](const IPointer::SButtonEvent& event, Event::SCallbackInfo&) {
        const bool DOWN = event.state == WL_POINTER_BUTTON_STATE_PRESSED;
        if (!g_hand->ours && DOWN)
            g_hand->fingers.drop();
        if (event.button != BTN_LEFT)
            g_hand->command = false;
        else if (DOWN) {
            g_hand->command = (static_cast<uint32_t>(g_pInputManager->getModsFromAllKBs()) & (SHIFT | CTRL | ALT | SUPER)) == SUPER;
            g_hand->at      = Pointer::mgr()->untransformedPosition();
        } else if (g_hand->command) {
            static auto THRESHOLD = CConfigValue<Config::INTEGER>("binds:drag_threshold");
            g_hand->command       = false;
            // The three fingers only ever hold something that moves.
            if (!g_hand->ours && *THRESHOLD > 0 && farFromPress() <= *THRESHOLD && g_layoutManager->dragController()->target() && !g_layoutManager->dragController()->dragThresholdReached())
                g_pEventLoopManager->doLater([] { // once the window has been let go of
                    if (g_hand)
                        click();
                });
        }
    }));
}

void Dynos::stopHand() {
    if (!g_hand)
        return;
    g_hand->fingers.drop();
    g_pEventLoopManager->removeTimer(g_hand->back);
    g_hand.reset();
}
