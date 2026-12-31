#include "Awake.hpp"

#include <QGuiApplication>
#ifdef HAVE_WAYLAND
#include <qpa/qplatformnativeinterface.h>
#include <wayland-client.h>

// zwp_idle_inhibit_manager_v1 and its inhibitor, written out: three requests are not worth a generator.
extern const wl_interface photon_inhibitor;
namespace {
    const wl_interface* none[]      = {nullptr, nullptr};
    const wl_interface* create[]    = {&photon_inhibitor, &wl_surface_interface};
    const wl_message    manager[]   = {{"destroy", "", none}, {"create_inhibitor", "no", create}};
    const wl_message    inhibitor[] = {{"destroy", "", none}};
    const wl_interface  MANAGER{"zwp_idle_inhibit_manager_v1", 1, 2, manager, 0, nullptr};

    wl_proxy* theManager() {                                   // looked for once
        static wl_proxy* found = [] {
            auto*     wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
            wl_proxy* it      = nullptr;
            if (!wayland)
                return it;
            auto*                             display  = wayland->display();
            auto*                             queue    = wl_display_create_queue(display); // of our own, so that nothing of Qt's is taken away
            auto*                             wrapper  = static_cast<wl_display*>(wl_proxy_create_wrapper(display));
            wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper), queue);
            auto*                             registry = wl_display_get_registry(wrapper);
            static const wl_registry_listener listen{[](void* to, wl_registry* r, uint32_t name, const char* what, uint32_t) {
                                                         if (qstrcmp(what, MANAGER.name) == 0)
                                                             *static_cast<wl_proxy**>(to) = static_cast<wl_proxy*>(wl_registry_bind(r, name, &MANAGER, 1));
                                                     },
                [](void*, wl_registry*, uint32_t) {}};
            wl_registry_add_listener(registry, &listen, &it);
            wl_display_roundtrip_queue(display, queue);
            if (it)
                wl_proxy_set_queue(it, nullptr);               // it has no events: it may live on without the queue
            wl_registry_destroy(registry);
            wl_proxy_wrapper_destroy(wrapper);
            wl_event_queue_destroy(queue);
            return it;
        }();
        return found;
    }
}
const wl_interface photon_inhibitor{"zwp_idle_inhibitor_v1", 1, 1, inhibitor, 0, nullptr};

struct Awake::Hold {
    wl_proxy* at = nullptr;
    ~Hold() {
        if (at)
            wl_proxy_marshal_flags(at, 0, nullptr, 1, WL_MARSHAL_FLAG_DESTROY);
    }
    static std::unique_ptr<Hold> of(QQuickWindow* w) {
        auto* m       = theManager();
        auto* surface = m && w->handle() ? static_cast<wl_surface*>(QGuiApplication::platformNativeInterface()->nativeResourceForWindow("surface", w)) : nullptr;
        if (!surface)
            return nullptr;
        auto h = std::make_unique<Hold>();
        h->at  = wl_proxy_marshal_flags(m, 1, &photon_inhibitor, 1, 0, nullptr, surface);
        return h->at ? std::move(h) : nullptr;
    }
};
#else
struct Awake::Hold {
    static std::unique_ptr<Hold> of(QQuickWindow*) { return std::make_unique<Hold>(); }
};
#endif

Awake::Awake(QObject* parent) : QObject(parent) {}
Awake::~Awake() = default;
void Awake::setWindow(QQuickWindow* w) {
    if (m_window == w)
        return;
    if (m_window)
        m_window->disconnect(this);
    m_hold.reset();
    m_window = w;
    if (w)                                                     // the surface goes with the window: then the wish goes first
        connect(w, &QWindow::visibleChanged, this, [this](bool there) { if (!there) m_hold.reset(); decide(); });
    decide();
}
void Awake::setOn(bool on) {
    if (m_on == on)
        return;
    m_on = on;
    decide();
}
void Awake::decide() {
    const bool want = m_on && m_window && m_window->isVisible();
    if (!want)
        m_hold.reset();
    else if (!m_hold)
        m_hold = Hold::of(m_window);
    emit changed();
}
