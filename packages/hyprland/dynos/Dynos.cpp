#include "Dynos.hpp"
#include "WindowMenus.hpp"
#include "Call.hpp"
#include "First.hpp"
#include "Genie.hpp"
#include "Glass.hpp"
#include "Hand.hpp"
#include "KeyMap.hpp"
#include "Names.hpp"
#include "Overview.hpp"
#include "Part.hpp"
#include "Places.hpp"
#include "Quick.hpp"
#include "Ready.hpp"
#include "Room.hpp"
#include "Throw.hpp"

#include "../Compositor.hpp"
#include "../animation/AnimationManager.hpp"
#include "../config/shared/actions/ConfigActions.hpp"
#include "../config/supplementary/executor/Executor.hpp"
#include "../desktop/state/FocusState.hpp"
#include "../desktop/state/ViewState.hpp"
#include "../desktop/state/WindowState.hpp"
#include "../desktop/view/LayerSurface.hpp"
#include "../desktop/view/WLSurface.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../desktop/view/window/WindowPresentation.hpp"
#include "../desktop/view/window/WindowEffectsController.hpp"
#include "../desktop/view/window/WindowMetadata.hpp"
#include "../devices/IKeyboard.hpp"
#include "../event/EventBus.hpp"
#include "../ipc/s1/S1.hpp"
#include "../ipc/s2/S2.hpp"
#include "../managers/SeatManager.hpp"
#include "../managers/SessionLockManager.hpp"
#include "../managers/eventLoop/EventLoopManager.hpp"
#include "../managers/eventLoop/EventLoopTimer.hpp"
#include "../managers/fullscreen/FullscreenController.hpp"
#include "../managers/input/InputManager.hpp"
#include "../output/Monitor.hpp"
#include "../protocols/core/Compositor.hpp"
#include "../pointer/PointerManager.hpp"
#include "../render/Renderer.hpp"
#include "../render/transformer/TransformerList.hpp"
#include "../state/MonitorState.hpp"
#include "../xwayland/XWayland.hpp"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <sstream>

using namespace Dynos;

static constexpr const char* HIDDEN  = "special:hidden"; // DynoShell looks for minimized windows there
static constexpr const char* VERSION = "1";
static constexpr uint32_t    OPTION_TAP = 400; // ms

namespace {
    struct SState {
        CKeyMap                        map;
        std::vector<SName>             names;
        std::string                    keyProblems;
        CKeyTranslator                 keys{map,
                            {.key = [](uint32_t key, bool down) { g_pSeatManager->tellKey(SState::time, key, down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED); },
                             .mods =
                                 [](uint8_t mods) {
                                     const auto KEYBOARD = g_pSeatManager->m_keyboard.lock();
                                     if (!KEYBOARD)
                                         return;
                                     const auto& NOW = KEYBOARD->m_modifiersState;
                                     g_pSeatManager->tellMods(modifiers(NOW.depressed), NOW.latched, NOW.locked, NOW.group);
                                 },
                             .option =
                                 [] {
                                     if (SState::time - SState::optionDown < OPTION_TAP) // held longer: it was meant for something else
                                         IPC::Socket2::sock()->postEvent({.event = "dynos", .data = "option,"});
                                 }}};
        UP<CAppMenus>                  menus;
        UP<CGtkMenus>                  gtkMenus;
        std::map<std::string, CBox>    places; // address of a window, or "default"
        eDockEffect                    effect  = DOCK_EFFECT_GENIE;
        float                          seconds = 0; // 0: as long as it takes to fall there
        CCall                          call;
        SP<CEventLoopTimer>            callWaits;
        std::vector<PHLWINDOWREF>      moving;
        struct SLeaving {
            PHLWINDOWREF          window;
            CBox                  dock;
            std::function<void()> then;
            bool                  seen = false; // the photograph is being taken
        };
        std::vector<SLeaving>          leaving;
        struct SMemory {
            PHLWINDOWREF window;
            Picture      glass;
        };
        std::vector<SMemory>           memories; // of the windows in the Dock
        std::vector<CHyprSignalListener> listeners;
        SP<IPC::Socket1::SCommand>     command;
        CQuick                         quick;
        SP<CEventLoopTimer>            quickUntil;
        Time::steady_tp                quickSince;

        static inline uint32_t         time = 0, optionDown = 0;
    };
    UP<SState> g_state;
}

// ---- keys ----------------------------------------------------------------------
static void readKeys() {
    g_state->map.clear();
    g_state->keyProblems.clear();
    const char* CONFIG = getenv("XDG_CONFIG_HOME");
    const char* HOME   = getenv("HOME");
    const auto  OWN    = std::string(CONFIG && *CONFIG ? CONFIG : std::string(HOME ? HOME : "") + "/.config") + "/dynos/keys.conf";
    for (const auto& path : {std::string("/usr/share/dynos/keys.conf"), OWN}) {
        std::ifstream in(path);
        if (!in)
            continue;
        std::stringstream text;
        text << in.rdbuf();
        if (const auto PROBLEMS = g_state->map.add(text.str()); !PROBLEMS.empty())
            g_state->keyProblems += path + ":\n" + PROBLEMS;
    }
}

// Darling loads the program of a Mac app with a loader of its own, and puts the place of the program first.
static bool isMac(pid_t pid) {
    std::error_code none;
    const auto      PLACE = std::format("/proc/{}/", pid);
    if (std::filesystem::read_symlink(PLACE + "exe", none).filename().string().starts_with("mldr"))
        return true;
    std::ifstream in(PLACE + "cmdline");
    std::string   first;
    std::getline(in, first, '\0');
    return first.contains(".app/Contents/MacOS/");
}

// name-apps writes them whenever an app is installed or updated.
static void readNames() {
    std::ifstream     in("/usr/local/share/dynos/names");
    std::stringstream text;
    if (in)
        text << in.rdbuf();
    g_state->names = namesOf(text.str());
}

std::string Dynos::titled(const std::string& app, const std::string& title) {
    return g_state ? named(g_state->names, app, title) : title;
}

static std::string appOf(SP<CWLSurfaceResource> surface) {
    const auto OURS = Desktop::View::CWLSurface::fromResource(surface);
    const auto VIEW = OURS ? OURS->view() : nullptr;
    if (!VIEW)
        return "";
    if (const auto WINDOW = Desktop::View::CWindow::fromView(VIEW); WINDOW)
        return (isMac(WINDOW->backend().pid()) ? "mac:" : "") + WINDOW->metadata().appID();
    if (const auto PANEL = Desktop::View::CLayerSurface::fromView(VIEW); PANEL)
        return "layer:" + PANEL->m_namespace;
    return "";
}

std::vector<uint32_t> Dynos::keyboardEnters(SP<CWLSurfaceResource> surface, const std::vector<uint32_t>& down) {
    return g_state ? g_state->keys.enter(appOf(surface), down) : down;
}

void Dynos::keyboardLeaves() {
    if (g_state)
        g_state->keys.leave();
}

void Dynos::key(uint32_t timeMs, uint32_t key, bool down) {
    SState::time = timeMs;
    if (down && (key == KEY_LEFTALT || key == KEY_RIGHTALT))
        SState::optionDown = timeMs;
    if (!down && (key == KEY_LEFTMETA || key == KEY_RIGHTMETA)) // the end of ⌘Tab
        IPC::Socket2::sock()->postEvent({.event = "dynos", .data = "command,"});
    if (g_state)
        g_state->keys.key(key, down);
    else
        g_pSeatManager->tellKey(timeMs, key, down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
}

static float sharpest() {
    float scale = 1;
    for (const auto& screen : State::monitorState()->monitors())
        scale = std::max(scale, screen->m_scale);
    return scale;
}

std::string Dynos::resources() {
    return std::format("Xft.dpi:\t{}\nXcursor.size:\t{}\n", std::lround(96 * sharpest()), std::lround(24 * sharpest()));
}

float Dynos::pointerScale(SP<CWLSurfaceResource> pointer) {
    static auto DOTS = CConfigValue<Config::INTEGER>("xwayland:force_zero_scaling");
    const bool  X11  = g_pXWayland && g_pXWayland->m_server && pointer->client() == g_pXWayland->m_server->m_xwaylandClient;
    return X11 && *DOTS ? sharpest() : pointer->m_current.scale;
}

// The app's idea of the four modifiers, everything else (Caps Lock, AltGr, …) as it is.
uint32_t Dynos::modifiers(uint32_t depressed) {
    constexpr uint32_t SHIFT = 1 << 0, CTRL = 1 << 2, ALT = 1 << 3, SUPER = 1 << 6;
    if (!g_state)
        return depressed;
    const auto TOLD = g_state->keys.told();
    return (depressed & ~(SHIFT | CTRL | ALT | SUPER)) | (TOLD & MOD_SHIFT ? SHIFT : 0) | (TOLD & MOD_CTRL ? CTRL : 0) | (TOLD & MOD_ALT ? ALT : 0) | (TOLD & MOD_SUPER ? SUPER : 0);
}

// ---- the Dock ------------------------------------------------------------------
static std::string address(PHLWINDOW window) {
    return std::format("0x{:x}", reinterpret_cast<uintptr_t>(window.get()));
}

static CBox placeOf(PHLWINDOW window, const std::optional<CBox>& given) {
    if (given)
        return *given;
    for (const auto& name : {address(window), std::string("default")}) {
        if (const auto PLACE = g_state->places.find(name); PLACE != g_state->places.end())
            return PLACE->second;
    }
    const auto MONITOR = window->m_monitor.lock();
    if (!MONITOR)
        return {0, 0, 48, 48};
    return {MONITOR->m_position.x + MONITOR->m_size.x / 2 - 24, MONITOR->m_position.y + MONITOR->m_size.y - 56, 48, 48};
}

static void tell(const std::string& what, PHLWINDOW window) {
    IPC::Socket2::sock()->postEvent({.event = "dynos", .data = what + "," + address(window)});
}

void Dynos::windowPlaced(PHLWINDOW window) {
    if (g_state && window)
        tell("placed", window);
}

static CGenieTransformer* genieOf(PHLWINDOW window) {
    return window->effects().transformers()->get<CGenieTransformer>();
}

static void tickGenies() {
    if (!g_state || g_state->moving.empty())
        return;
    bool any = false;
    for (const auto& ref : std::vector(g_state->moving)) {
        const auto WINDOW = ref.lock();
        auto*      genie  = WINDOW ? genieOf(WINDOW) : nullptr;
        if (genie && genie->tick()) {
            any = true;
            continue;
        }
        std::erase(g_state->moving, ref);
        if (genie)
            g_pEventLoopManager->doLater([ref] {
                if (const auto WINDOW = ref.lock(); WINDOW) {
                    if (auto* genie = genieOf(WINDOW); genie)
                        genie->finish();
                }
            });
    }
    if (any && Animation::mgr())
        Animation::mgr()->requestTick();
}

static void takeGenieOff(PHLWINDOW window) {
    g_pHyprRenderer->damageWindow(window);
    window->effects().transformers()->remove<CGenieTransformer>();
    g_pHyprRenderer->damageWindow(window);
}

// As on a Mac: with Shift one can watch.
static bool inSlowMotion() {
    const auto KEYBOARD = g_pSeatManager->m_keyboard.lock();
    return KEYBOARD && (KEYBOARD->m_modifiersState.depressed & (1 << 0));
}

static void send(PHLWINDOW window, const CBox& dock, bool into, std::function<void()> then, Picture seen = nullptr) {
    if (auto* genie = genieOf(window); genie)
        genie->turn(dock, into, std::move(then));
    else {
        window->effects().transformers()->emplace<CGenieTransformer>(PHLWINDOWREF{window}, dock, into, g_state->effect, g_state->seconds, inSlowMotion() ? 8.F : 1.F, std::move(then),
                                                                     std::move(seen));
        std::erase_if(g_state->memories, [&](const auto& memory) {
            const bool ITS = memory.window.lock() == window;
            if (ITS && genieOf(window))
                genieOf(window)->remember(memory.glass);
            return ITS || memory.window.expired();
        });
    }
    if (!std::ranges::contains(g_state->moving, PHLWINDOWREF{window}))
        g_state->moving.emplace_back(window);
    g_pHyprRenderer->damageWindow(window);
    if (window->m_monitor)
        window->m_monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
    if (Animation::mgr())
        Animation::mgr()->requestTick();
}

static auto leavingOf(PHLWINDOW window) {
    return std::ranges::find_if(g_state->leaving, [&](const auto& one) { return one.window.lock() == window; });
}

// It goes with the next picture of the screen: that one is what it is photographed from.
static void leave(PHLWINDOW window, const CBox& dock, std::function<void()> then) {
    if (genieOf(window)) {
        send(window, dock, true, std::move(then));
        return;
    }
    if (const auto AT = leavingOf(window); AT != g_state->leaving.end())
        return;
    std::erase_if(g_state->leaving, [](const auto& one) { return one.window.expired(); });
    g_state->leaving.emplace_back(window, dock, std::move(then));
    g_pHyprRenderer->damageWindow(window);
    if (window->m_monitor)
        window->m_monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_ANIMATION);
}

eOnItsWay Dynos::onItsWay(PHLWINDOW window) {
    if (!g_state || !window)
        return HERE;
    if (const auto* GENIE = genieOf(window); GENIE)
        return GENIE->ready() ? PICTURED : GOES;
    const auto AT = leavingOf(window);
    return AT != g_state->leaving.end() && !AT->seen ? LEAVES : HERE;
}

void Dynos::photograph(Render::CRenderContext& ctx, PHLWINDOW window, const SBody& body) {
    if (auto* genie = genieOf(window); genie) {
        genie->setBody(body);
        return;
    }
    const auto AT = leavingOf(window);
    if (AT == g_state->leaving.end() || AT->seen)
        return;
    AT->seen = true;
    g_pHyprRenderer->addPassElement(ctx, makeUnique<CPhotograph>(body, [ref = PHLWINDOWREF{window}](Picture picture) {
        // Not in the middle of a picture of the screen.
        g_pEventLoopManager->doLater([ref, picture] {
            const auto WINDOW = ref.lock();
            if (!g_state || !WINDOW)
                return;
            const auto AT = leavingOf(WINDOW);
            if (AT == g_state->leaving.end())
                return; // it was called back
            const auto ONE = *AT;
            g_state->leaving.erase(AT);
            if (validMapped(WINDOW))
                send(WINDOW, ONE.dock, true, ONE.then, picture);
        });
    }));
}

bool Dynos::drawPicture(Render::CRenderContext& ctx, PHLWINDOW window, const CBox& where, const CRegion& damage) {
    if (onItsWay(window) != PICTURED)
        return false;
    genieOf(window)->draw(ctx, where, damage);
    return true;
}

static bool animates() {
    static auto ON = CConfigValue<Config::INTEGER>("animations:enabled");
    return *ON && g_state->effect != DOCK_EFFECT_NONE;
}

bool Dynos::minimized(PHLWINDOW window) {
    return window && window->m_workspace && window->m_workspace->addressableName() == HIDDEN;
}

bool Dynos::forMenus(const wl_global* global) {
    return g_state && ((g_state->menus && g_state->menus->getGlobal() == global) || (g_state->gtkMenus && g_state->gtkMenus->getGlobal() == global));
}

void Dynos::minimize(PHLWINDOW window, std::optional<CBox> dock) {
    if (!g_state || !validMapped(window) || minimized(window))
        return;
    const auto MOVE = [ref = PHLWINDOWREF{window}] {
        const auto WINDOW = ref.lock();
        if (!validMapped(WINDOW))
            return;
        Config::Actions::moveToWorkspace(HIDDEN, true, WINDOW);
        // It is in the Dock already: Hyprland would fade it out once more where it was.
        WINDOW->presentation().alpha(Desktop::View::WINDOW_ALPHA_MOVE_TO_WORKSPACE)->setValueAndWarp(1.F);
        WINDOW->presentation().resetMonitorMovedFrom();
        if (auto* genie = genieOf(WINDOW); genie && genie->memory())
            g_state->memories.emplace_back(WINDOW, genie->memory());
        takeGenieOff(WINDOW);
        tell("minimized", WINDOW);
    };
    // On a Mac a full-screen window cannot go into the Dock. Here it can, without a show.
    if (!animates() || Fullscreen::controller()->isFullscreen(window) || !window->m_workspace || !window->m_workspace->visible())
        MOVE();
    else {
        tell("minimizing", window);
        leave(window, placeOf(window, dock), MOVE);
    }
}

void Dynos::restore(PHLWINDOW window, std::optional<CBox> dock) {
    if (!g_state || !validMapped(window))
        return;
    std::erase_if(g_state->leaving, [&](const auto& one) { return one.window.lock() == window; }); // it has not gone yet
    const bool ON_ITS_WAY = genieOf(window) != nullptr;
    const bool WAS        = minimized(window);
    if (WAS) {
        const auto MONITOR = Desktop::focusState()->monitor();
        if (!MONITOR || !MONITOR->m_activeWorkspace)
            return;
        if (animates()) // before it is seen for the first time
            send(window, placeOf(window, dock), false, nullptr);
        Config::Actions::moveToWorkspace(MONITOR->m_activeWorkspace, true, window);
        // Hyprland would fade it in as well. It is photographed in its first picture, and would be next to nothing in it.
        window->presentation().alpha(Desktop::View::WINDOW_ALPHA_MOVE_FROM_WORKSPACE)->setValueAndWarp(1.F);
    }
    if ((WAS || ON_ITS_WAY) && animates())
        send(window, placeOf(window, dock), false, [ref = PHLWINDOWREF{window}] {
            if (const auto WINDOW = ref.lock(); WINDOW)
                takeGenieOff(WINDOW);
        });
    // An app that asks for attention makes Hyprland open the place where minimized windows are.
    if (const auto MONITOR = window->m_monitor.lock(); MONITOR && MONITOR->m_activeSpecialWorkspace && MONITOR->m_activeSpecialWorkspace->addressableName() == HIDDEN)
        MONITOR->setSpecialWorkspace(nullptr);
    Desktop::focusState()->fullWindowFocus(window, Desktop::FOCUS_REASON_DISPATCH_FOCUSWINDOW);
    if (window->isFloating())
        Desktop::windowState()->raise(window);
    if (WAS)
        tell("restored", window);
}

// ---- hyprctl dynos … -------------------------------------------------------------
static std::optional<CBox> readBox(std::istringstream& in) {
    CBox box;
    return in >> box.x >> box.y >> box.w >> box.h ? std::optional{box} : std::nullopt;
}

static std::string onCommand(const std::string& request) {
    std::istringstream in(request);
    std::string        self, verb, what;
    in >> self >> verb >> what;

    if (verb == "state") {
        std::string windows;
        for (const auto& w : Desktop::windowState()->windows()) {
            if (validMapped(w) && minimized(w))
                windows += (windows.empty() ? "\"" : ", \"") + address(w) + "\"";
        }
        std::string problems;
        for (const auto C : g_state->keyProblems)
            problems += C == '\n' ? std::string("\\n") : C == '"' || C == '\\' ? std::string("\\") + C : std::string(1, C);
        return std::format("{{\"version\": \"{}\", \"effect\": {}, \"seconds\": {:.2f}, \"minimized\": [{}], \"keyProblems\": \"{}\"}}", VERSION, static_cast<int>(g_state->effect),
                           g_state->seconds, windows, problems);
    }
    if (verb == "keys" && what == "reload") {
        readKeys();
        readNames();
        return g_state->keyProblems.empty() ? "ok" : g_state->keyProblems;
    }
    if (verb == "first")
        return sayFirst() + "\n" + sayReady();
    if (verb == "press") {
        const auto CHORD = parseChord(what);
        if (!CHORD || !CHORD->key)
            return "not a shortcut: " + what;
        g_state->keys.press(*CHORD);
        return "ok";
    }
    if (verb == "menus") { // where the menus of each window are; an X11 window told the registrar (menu-registrar.c) its number
        std::string all;
        for (const auto& w : Desktop::windowState()->windows()) {
            if (!validMapped(w))
                continue;
            const auto* MENU = g_state->menus->of(w);
            if (!MENU)
                MENU = g_state->gtkMenus->of(w);
            const auto  ID   = w->backend().clientID();
            const auto  X    = ID.type == Desktop::View::eBackendType::WINDOW_BACKEND_X11 ? ID.id : 0;
            if (MENU || X)
                all += std::format("{}{{\"address\": \"{}\", \"service\": \"{}\", \"path\": \"{}\", \"window\": \"{}\", \"app\": \"{}\", \"xid\": {}, \"mac\": {}}}", all.empty() ? "" : ", ", address(w), MENU ? MENU->service : "", MENU ? MENU->path : "",
                                   MENU ? MENU->window : "", MENU ? MENU->app : "", X, isMac(w->backend().pid()));
        }
        return "[" + all + "]";
    }
    if (verb == "effect") {
        if (what == "genie" || what == "scale" || what == "none")
            g_state->effect = what == "genie" ? DOCK_EFFECT_GENIE : what == "scale" ? DOCK_EFFECT_SCALE : DOCK_EFFECT_NONE;
        else
            return "effect genie | scale | none [seconds]";
        if (float seconds = 0; in >> seconds)
            g_state->seconds = seconds <= 0 ? 0 : std::clamp(seconds, 0.05F, 5.F);
        return "ok";
    }
    if (verb == "places") { // "0x… x y w h; default x y w h"
        g_state->places.clear();
        std::istringstream all(request.substr(std::min(request.size(), request.find("places") + 6)));
        for (std::string one; std::getline(all, one, ';');) {
            std::istringstream part(one);
            std::string        name;
            part >> name;
            if (const auto BOX = readBox(part); BOX)
                g_state->places[name] = *BOX;
        }
        return "ok";
    }
    if (verb == "physics") { // "gravity 1.62", "amount 0"
        auto&      w      = world();
        const auto VALUES = std::map<std::string, std::pair<double*, std::pair<double, double>>>{{"gravity", {&w.gravity, {0.3, 30}}},
                                                                                                    {"friction", {&w.friction, {0.02, 2}}},
                                                                                                    {"film", {&w.film, {0.02, 1}}},
                                                                                                    {"restitution", {&w.restitution, {0, 0.95}}},
                                                                                                    {"amount", {&w.amount, {0, 1}}},
                                                                                                    {"tempo", {&w.tempo, {1, 3}}}};
        const auto WHICH  = VALUES.find(what);
        double     value  = 0;
        if (WHICH == VALUES.end() || !(in >> value))
            return "physics gravity | friction | film | restitution | amount | tempo <number>";
        *WHICH->second.first = std::clamp(value, WHICH->second.second.first, WHICH->second.second.second);
        makeSprings();
        return "ok";
    }
    if (verb == "glass") { // "default dark 0.8 7 1 0.6 0.25"
        std::string shade;
        SGlassLook  look;
        if (what.empty() || !(in >> shade) || (shade != "light" && shade != "dark"))
            return "glass <panel|window|default> light|dark [clearness 0..1.1] [contrast 1..15] [shine 0..2] [bend 0..1] [blur 0..1] [frost below cards 0..1]";
        look.dark = shade == "dark";
        for (const auto& [value, low, high] : {std::tuple{&look.clear, 0.F, 1.1F}, std::tuple{&look.contrast, 1.F, 15.F}, std::tuple{&look.shine, 0.F, 2.F}, std::tuple{&look.bend, 0.F, 1.F}, std::tuple{&look.blur, 0.F, 1.F}, std::tuple{&look.cards, 0.F, 1.F}}) {
            if (float number = 0; in >> number)
                *value = std::clamp(number, low, high);
            else
                break;
        }
        setGlassLook(what, look);
        for (const auto& monitor : State::monitorState()->monitors())
            g_pHyprRenderer->damageMonitor(monitor);
        return "ok";
    }
    if (verb == "throw") {
        const auto WINDOW = what == "active" ? Desktop::focusState()->window() : Desktop::viewState()->query().selector("address:" + what).runWindow();
        Vector2D   speed;
        if (!WINDOW || !(in >> speed.x >> speed.y))
            return "throw active|<address> <px/s to the right> <px/s down>";
        slide(WINDOW, speed);
        return "ok";
    }
    if (verb == "closer") { // the magnifier: where the pointer is, by a factor, or there and back
        static float last   = 2;
        float        factor = 0;
        if (what != "toggle" && (!(std::istringstream(what) >> factor) || factor <= 0))
            return "closer <factor> | toggle";
        const auto MONITOR = State::monitorState()->query().vec(Pointer::mgr()->untransformedPosition()).run();
        if (!MONITOR)
            return "no such screen";
        const float NOW = std::max(MONITOR->m_cursorZoom->goal(), 1.F), NEXT = what == "toggle" ? (NOW > 1 ? 1 : last) : std::clamp(NOW * factor, 1.F, 20.F);
        *MONITOR->m_cursorZoom = NEXT < 1.05F ? 1.F : NEXT;
        if (what == "toggle" && NOW > 1)
            last = NOW;
        return std::format("{:.2f}", MONITOR->m_cursorZoom->goal());
    }
    if (verb == "edges") {
        if (what != "on" && what != "off")
            return "edges on | off";
        edges(what == "on");
        return "ok";
    }
    if (verb == "sheets") { // the glass of Theorem, Tensor and Parallax (Room.hpp)
        if (what != "on" && what != "off")
            return "sheets on | off";
        sheets(what == "on");
        return "ok";
    }
    if (verb == "part") { // "part 0x… 0 0 0.5 1": the left half
        const auto  WINDOW = what == "active" ? Desktop::focusState()->window() : Desktop::viewState()->query().selector("address:" + what).runWindow();
        std::string first;
        if (!WINDOW)
            return "no such window";
        in >> first;
        if (first == "zoom") {
            zoom(WINDOW);
            return "ok";
        }
        if (first == "back")
            return placeBack(WINDOW) ? "ok" : "it is in no part of the screen";
        SArea              part;
        std::istringstream number(first);
        if (!(number >> part.x) || !(in >> part.y >> part.w >> part.h) || part.x < 0 || part.y < 0 || part.w <= 0 || part.h <= 0 || part.x + part.w > 1.001 || part.y + part.h > 1.001)
            return "part active|<address> zoom | back | <x> <y> <width> <height>, as parts of the screen: 0..1";
        place(WINDOW, part);
        return "ok";
    }
    if (verb == "minimize" || verb == "restore") {
        const auto WINDOW = what.empty() || what == "active" ? Desktop::focusState()->window() : Desktop::viewState()->query().selector("address:" + what).runWindow();
        if (!WINDOW)
            return "no such window";
        const auto BOX = readBox(in);
        verb == "minimize" ? minimize(WINDOW, BOX) : restore(WINDOW, BOX);
        return "ok";
    }
    return "usage: hyprctl dynos state | menus | keys reload | press <shortcut> | effect genie|scale|none [seconds] | physics <what> <number> | edges on|off | sheets on|off | glass <panel|window|default> light|dark [clearness] [contrast] [shine] [bend] [blur] [cards] | throw active|<address> <x> <y> | places <address|default> x y w h; … | "
           "part active|<address> zoom|back|<x> <y> <width> <height> | minimize|restore [active|<address>] [x y w h]";
}

static void sayCall(const std::vector<CCall::eWord>& words) {
    for (const auto WORD : words)
        IPC::Socket2::sock()->postEvent({.event = "dynos", .data = WORD == CCall::CALL_DOWN ? "dynio,down" : WORD == CCall::CALL_UP ? "dynio,up" : "dynio,cancel"});
}

// Something is about to appear.
static void quick() {
    const auto NOW = Time::steadyNow();
    if (NOW - g_state->quickSince < std::chrono::milliseconds(100))
        return; // a swipe says it with every picture
    g_state->quickSince = NOW;
    if (g_state->quick.begin())
        g_state->quickUntil->updateTimeout(std::chrono::milliseconds(CQuick::LASTS));
}

static bool quickKey(uint32_t code) {
    constexpr uint32_t CTRL = 1 << 2, ALT = 1 << 3, SUPER = 1 << 6;
    const auto         VIEW = Desktop::View::CWLSurface::fromResource(g_pSeatManager->m_state.keyboardFocus.lock());
    return CQuick::means(code, static_cast<uint32_t>(g_pInputManager->getModsFromAllKBs()) & (CTRL | ALT | SUPER), VIEW && Desktop::View::CLayerSurface::fromView(VIEW->view()));
}

static void startQuick() {
    g_state->quickUntil = makeShared<CEventLoopTimer>(std::nullopt, [](SP<CEventLoopTimer>, void*) { g_state->quick.end(); }, nullptr);
    g_pEventLoopManager->addTimer(g_state->quickUntil);
    auto&      events = Event::bus()->m_events;
    const auto LISTEN = [](auto&& listener) { g_state->listeners.push_back(std::move(listener)); };
    LISTEN(events.input.mouse.button.listen([](const IPointer::SButtonEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.input.mouse.axis.listen([last = Time::steady_tp{}](const IPointer::SAxisEvent&, Event::SCallbackInfo&) mutable {
        const auto NOW = Time::steadyNow();
        if (NOW - std::exchange(last, NOW) > std::chrono::milliseconds(300))
            quick(); // only as it begins: what goes on for long is fast by itself
    }));
    LISTEN(events.input.keyboard.key.listen([](const IKeyboard::SKeyEvent& event, Event::SCallbackInfo&) {
        if (event.state == WL_KEYBOARD_KEY_STATE_PRESSED && quickKey(event.keycode))
            quick();
    }));
    LISTEN(events.gesture.swipe.begin.listen([](const IPointer::SSwipeBeginEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.gesture.swipe.update.listen([](const IPointer::SSwipeUpdateEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.gesture.swipe.end.listen([](const IPointer::SSwipeEndEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.gesture.pinch.begin.listen([](const IPointer::SPinchBeginEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.gesture.pinch.update.listen([](const IPointer::SPinchUpdateEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.gesture.pinch.end.listen([](const IPointer::SPinchEndEvent&, Event::SCallbackInfo&) { quick(); }));
    LISTEN(events.window.open.listen([](PHLWINDOW) { quick(); }));
    LISTEN(events.window.close.listen([](PHLWINDOW) { quick(); }));
    LISTEN(events.layer.opened.listen([](PHLLS) { quick(); }));
    LISTEN(events.layer.closed.listen([](PHLLS) { quick(); }));
    LISTEN(events.workspace.active.listen([](PHLWORKSPACE) { quick(); }));
}

// logind knows whether the session is locked only when somebody says so. LocalSend (packages/localsend) and the disks (drives.c) ask it, and
// do nothing for a stranger in front of a locked Mac. A compositor in a window of another one speaks for nobody.
static void tellLocked(bool locked) {
    if (g_pCompositor->m_aqBackend->hasSession())
        Config::Supplementary::executor()->spawn(
            std::format("busctl call org.freedesktop.login1 /org/freedesktop/login1/session/auto org.freedesktop.login1.Session SetLockedHint b {}", locked));
}

void Dynos::start() {
    g_state = makeUnique<SState>();
    readKeys();
    readNames();
    startQuick();
    startFirst();
    startReady();
    auto& events = Event::bus()->m_events;
    g_state->listeners.push_back(events.tick.listen([] {
        tickGenies();
        tickSlides();
        tickPart();
        tickOverview();
    }));
    makeSprings();
    g_state->menus    = makeUnique<CAppMenus>([](PHLWINDOW window) { tell("menus", window); });
    g_state->gtkMenus = makeUnique<CGtkMenus>([](PHLWINDOW window) { tell("menus", window); });
    // DynoShell opens a submap while it records a shortcut, and has to see the keys as they are.
    g_state->listeners.push_back(events.keybinds.submap.listen([](const std::string& name) { g_state->keys.plain(!name.empty()); }));
    // Fn and Command call Dynio.
    g_state->callWaits = makeShared<CEventLoopTimer>(std::nullopt, [](SP<CEventLoopTimer>, void*) { sayCall(g_state->call.wait()); }, nullptr);
    g_pEventLoopManager->addTimer(g_state->callWaits);
    g_state->listeners.push_back(events.input.keyboard.key.listen([](const IKeyboard::SKeyEvent& event, Event::SCallbackInfo&) {
        if (event.state == WL_KEYBOARD_KEY_STATE_PRESSED && event.keycode != KEY_LEFTALT && event.keycode != KEY_RIGHTALT)
            g_state->keys.used(); // also when a shortcut of the desktop takes the key
        bool waits = false;
        sayCall(g_state->call.key(event.keycode, event.state == WL_KEYBOARD_KEY_STATE_PRESSED, waits));
        if (waits)
            g_state->callWaits->updateTimeout(std::chrono::milliseconds(CCall::WAIT));
    }));
    g_state->listeners.push_back(events.input.mouse.button.listen([](const IPointer::SButtonEvent&, Event::SCallbackInfo&) { g_state->keys.used(); }));
    g_state->listeners.push_back(g_pSessionLockManager->m_events.lock.listen([] { tellLocked(true); }));
    g_state->listeners.push_back(g_pSessionLockManager->m_events.unlock.listen([] { tellLocked(false); }));
    // Whatever gives a minimized window the focus means to see it.
    g_state->listeners.push_back(events.window.active.listen([](PHLWINDOW window, Desktop::eFocusReason) {
        if (minimized(window))
            g_pEventLoopManager->doLater([ref = PHLWINDOWREF{window}] {
                if (const auto WINDOW = ref.lock(); WINDOW && minimized(WINDOW))
                    restore(WINDOW);
            });
    }));
    g_state->command = IPC::Socket1::sock()->registerCommand(
        {.name = "dynos", .match = IPC::Socket1::COMMAND_MATCH_PREFIX, .handler = [](const IPC::Socket1::SRequest& request) { return IPC::Socket1::SResponse(onCommand(request.command)); }});
    startRoom();
    startPlaces();
    startHand();
    Titlebars::start();
}

void Dynos::stop() {
    if (!g_state)
        return;
    Titlebars::stop();
    stopReady();
    stopFirst();
    stopHand();
    stopRoom();
    stopPlaces();
    stopSlides();
    stopParts();
    stopOverview();
    for (const auto& ref : g_state->moving) {
        if (const auto WINDOW = ref.lock(); WINDOW)
            WINDOW->effects().transformers()->remove<CGenieTransformer>();
    }
    IPC::Socket1::sock()->unregisterCommand(g_state->command);
    g_pEventLoopManager->removeTimer(g_state->callWaits);
    g_pEventLoopManager->removeTimer(g_state->quickUntil);
    g_state.reset();
}
