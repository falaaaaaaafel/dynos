# Turns DynoShell's title bar plugin into a part of Hyprland itself. Run once for each version of it.
import re,sys,os
src,dst=sys.argv[1:3]
def read(f): return open(os.path.join(src,f)).read()
def write(f,s): open(os.path.join(dst,f),"w").write(s)
def rep(s,a,b,n=1):
    assert s.count(a)==n,(s.count(a),a[:90]); return s.replace(a,b)
version=read("VERSION").strip()
inc=lambda s: re.sub(r'#include <hyprland/src/([^>]+)>',r'#include "../\1"',s)
own=lambda s: re.sub(r'#include "(compat|fade|options|paint)\.hpp"',r'#include "titlebar-\1.hpp"',s)
corner={"paint.hpp":[('''        double rounding = 0; // of the window: a very round corner pushes the buttons inwards
''','''        double rounding = 0; // of the window: a very round corner pushes the buttons inwards
        double power    = 2; // how it bends, see Corner.hpp
''')],"paint.cpp":[('''#include "titlebar-paint.hpp"
''','''#include "titlebar-paint.hpp"
#include "Corner.hpp"
'''),('''        const double top   = (o.height - o.button) / 2.0;
        const double above = std::max(0.0, bar.rounding - top);
        const double inset = bar.rounding - std::sqrt(std::max(0.0, bar.rounding * bar.rounding - above * above));
''','''        const double top   = (o.height - o.button) / 2.0;
        const double inset = Dynos::cornerInset(bar.rounding, bar.power, top);
''')]}
for f in ("options.hpp","options.cpp","paint.hpp","paint.cpp","fade.hpp","fade.cpp"):
    s=own(inc(read(f)))
    for a,b in corner.get(f,[]): s=rep(s,a,b)
    write("titlebar-"+f,s)
c=inc(read("compat.hpp"))
c=rep(c,'''#ifndef DYNO_HYPR
#error "Build with -DDYNO_HYPR=55, 56 or 57 (build.sh does)."
#endif

#include "../plugins/PluginAPI.hpp"
''','''#define DYNO_HYPR 57 // dynOS builds this into Hyprland 0.57
''')
a=c.index("    inline void registerCommand("); b=c.index("    // ---- drawing ---")
c=c[:a]+'''    inline SP<IPC::Socket1::SCommand> registerCommand(const std::string& name, std::function<std::string(const std::string&)> answer) {
        return IPC::Socket1::sock()->registerCommand(
            {.name = name, .match = IPC::Socket1::COMMAND_MATCH_PREFIX, .handler = [answer](const IPC::Socket1::SRequest& request) { return IPC::Socket1::SResponse(answer(request.command)); }});
    }

'''+c[b:]
c=rep(c,"#define WLR_USE_UNSTABLE\n","#ifndef WLR_USE_UNSTABLE\n#define WLR_USE_UNSTABLE\n#endif\n")
write("titlebar-compat.hpp",c)
t=own(inc(read("titlebars.cpp")))
t=rep(t,'#include "titlebar-paint.hpp"\n','#include "titlebar-paint.hpp"\n#include "Dynos.hpp"\n#include "Lights.hpp"\n\n#include "../devices/IKeyboard.hpp"\n#include "../managers/eventLoop/EventLoopTimer.hpp"\n')
t=rep(t,"    HANDLE                       g_handle = nullptr;\n",f'    constexpr const char*        DYNO_VERSION = "{version}"; // of DynoShell\'s own, which then has nothing to load\n    SP<IPC::Socket1::SCommand>   g_command;\n    SP<CEventLoopTimer>          g_rest;  // the pointer rests on the green button\n')
t=rep(t,'HyprlandAPI::invokeHyprctlCommand("dispatch", lua);','IPC::Socket1::sock()->invoke("/dispatch " + lua);')
# The apps of dynOS have their buttons in their own toolbar.
t=rep(t,"if (SHOW == SHOW_NEVER || noBorder(WINDOW)",'if (SHOW == SHOW_NEVER || windowClass(WINDOW).starts_with("org.dynos.") || noBorder(WINDOW)')
t=rep(t,"HyprlandAPI::addWindowDecoration(g_handle, w, std::move(bar));","w->presentation().addDecoration(std::move(bar));")
t=rep(t,'''            dispatchLater("hl.dsp.window.move({ workspace = \\"" + g_options.hidden + "\\", follow = false, " + luaWindow(m_window.lock()) + " })");''','''            later([ref = m_window] { Dynos::minimize(ref.lock()); });''')
t=rep(t,'''                default:
                    g_menuOf = m_self;
                    openMenu(BOX.x + buttonsLeft(g_options, shape(BOX)) + 2 * (g_options.button + g_options.gap) + g_options.button / 2.0, BOX.y + BOX.h);
                    break;
            }
        }
''','''                // As on a Mac: full screen, or with Option as large as the desktop. The menu comes when the pointer rests there.
                default: {
                    const auto KEYBOARD = g_pSeatManager->m_keyboard.lock();
                    const bool OPTION   = KEYBOARD && (KEYBOARD->m_modifiersState.depressed & (1 << 3));
                    dispatchLater(std::string("hl.dsp.window.fullscreen({ mode = \\"") + (OPTION ? "maximized" : "fullscreen") + "\\", " + luaWindow(WINDOW) + " })");
                    break;
                }
            }
        }

        void arrangeMenu() {
            if (!validMapped(m_window) || !m_shown || g_press.bar)
                return;
            const auto BOX = onScreen();
            g_menuOf       = m_self;
            openMenu(BOX.x + buttonsLeft(g_options, shape(BOX)) + 2 * (g_options.button + g_options.gap) + g_options.button / 2.0, BOX.y + BOX.h);
        }
''')
t=rep(t,'''            const auto BOX     = onScreen();
            const bool BUTTONS = on && buttonAt(g_options, shape(BOX), at.x - BOX.x, at.y - BOX.y) != BUTTON_NONE;
''','''            const auto BOX     = onScreen();
            const auto ON      = on ? buttonAt(g_options, shape(BOX), at.x - BOX.x, at.y - BOX.y) : BUTTON_NONE;
            const bool BUTTONS = ON != BUTTON_NONE;
            const bool GREEN   = BUTTONS && ON != BUTTON_CLOSE && ON != BUTTON_MINIMISE;
            if (GREEN != m_greenHovered && g_rest) {
                m_greenHovered = GREEN;
                if (GREEN)
                    g_restsOn = m_self;
                g_rest->updateTimeout(GREEN ? std::optional<Time::steady_dur>{std::chrono::milliseconds(550)} : std::nullopt);
            }
''')
t=rep(t,'''        bool                m_buttonsHovered = false;
''','''        bool                m_buttonsHovered = false;
        bool                m_greenHovered   = false;
''')
t=rep(t,'''    WP<CTitlebar>                g_hovered;
''','''    WP<CTitlebar>                g_hovered;
    WP<CTitlebar>                g_restsOn;
''')
# state(): not a file that could be unloaded
a=t.index("        // Where Hyprland loaded this from"); b=t.index("        std::string out   = std::format(")
t=t[:a]+"        // No path: this is not a plugin, and nobody can unload it.\n"+t[b:]
t=rep(t,'DYNO_VERSION, jsonString(KNOWN ? here.dli_fname : ""), g_on,','DYNO_VERSION, jsonString(""), g_on,')
t=rep(t,"    void        onCommandAnchor() {}\n\n","")
t=rep(t,"#include <dlfcn.h>\n","")
a=t.index("APICALL EXPORT std::string PLUGIN_API_VERSION()"); b=t.index("    auto& events = Event::bus()->m_events;")
t=t[:a]+"""void Titlebars::start() {
    g_rest = makeShared<CEventLoopTimer>(std::nullopt,
                                         [](SP<CEventLoopTimer> self, void*) {
                                             self->updateTimeout(std::nullopt);
                                             if (g_restsOn && g_hovered == g_restsOn)
                                                 g_restsOn->arrangeMenu();
                                         },
                                         nullptr);
    g_pEventLoopManager->addTimer(g_rest);

"""+t[b:]
t=rep(t,"    registerCommand(handle, COMMAND, onCommand);","    g_command = registerCommand(COMMAND, onCommand);")
t=re.sub(r'\n    return \{"dynoshell-titlebars"[^\n]*\n',"\n",t)
a=t.index("APICALL EXPORT void PLUGIN_EXIT() {"); b=t.index("    g_leaving = true;")
t=t[:a]+"void Titlebars::stop() {\n    // The listeners are gone first, so nothing asks for a bar that is not there.\n"+t[b:]
t=rep(t,"    g_listeners.clear();\n","    g_listeners.clear();\n    IPC::Socket1::sock()->unregisterCommand(g_command);\n    g_pEventLoopManager->removeTimer(g_rest);\n    g_rest.reset();\n")
t=rep(t,'''            return {.width = box.w, .rounding = rounding(m_window.lock())};
''','''            return {.width = box.w, .rounding = rounding(m_window.lock()), .power = roundingPower(m_window.lock())};
''')
# Every window has the three lights, see Lights.hpp.
t=rep(t,'''            m_shown = SHOW == SHOW_ALWAYS || !drawsItsOwn(WINDOW);
        }
''','''            m_shown = SHOW == SHOW_ALWAYS || !drawsItsOwn(WINDOW) || lacksLights(WINDOW);
        }

        // It draws a bar of its own, but without our three lights: then ours comes above it.
        bool lacksLights(PHLWINDOW w) {
            if (isPanel(w))
                return false;
            if (!m_lights)
                m_lights = Dynos::drawsLights(w->backend().pid());
            return !*m_lights;
        }

        // Without a bar on purpose: a splash screen, a panel that belongs to a window, a game over the whole screen.
        bool isPanel(PHLWINDOW w) {
            const auto MIN = w->minSize(), MAX = w->maxSize();
            if (w->backend().parent() || w->backend().traits().modal || w->backend().traits().transient || (MIN && MAX && *MIN == *MAX))
                return true;
#ifndef NO_XWAYLAND
            const auto X11 = x11Surface(w);
            const auto ON  = w->m_monitor.lock();
            if (X11 && ON && !m_fills)
                m_fills = X11->m_geometry.w >= ON->m_pixelSize.x && X11->m_geometry.h >= ON->m_pixelSize.y;
#endif
            return m_fills.value_or(false);
        }
''')
t=rep(t,'''        std::optional<bool> m_x11DrawsItsOwn;
''','''        std::optional<bool> m_x11DrawsItsOwn;
        std::optional<bool> m_lights, m_fills; // asked once
''')
write("titlebars.cpp",t)
print("version",version, "left:", re.findall(r'.*(?:HyprlandAPI|HANDLE|APICALL|hyprland/src).*',t+c))
