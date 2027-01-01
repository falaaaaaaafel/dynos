#include "Solid.hpp"

#include <QQuickWindow>
#include <QtMath>
#ifndef Q_OS_MACOS
#include <QGuiApplication>
#include <QLibraryInfo>
#include <qpa/qplatformnativeinterface.h>
#include <wayland-client.h>
#endif

Solid* Solid::of(QQuickWindow* window) {
    auto* known = window->findChild<Solid*>(Qt::FindDirectChildrenOnly);
    return known ? known : new Solid(window);
}

Solid::Solid(QQuickWindow* window) : QObject(window), m_window(window) {
    // The thread that draws does this while the one of the window waits: what is read here belongs to the picture that follows.
    connect(window, &QQuickWindow::beforeSynchronizing, this, &Solid::tell, Qt::DirectConnection);
    // A window that was hidden gets a new surface, perhaps at the same address.
    connect(window, &QWindow::visibleChanged, this, [this] { m_surface = nullptr; });
}

void Solid::set(const QRectF& part) {
    // Only whole pixels that are all covered.
    const QPoint from(qCeil(part.left()), qCeil(part.top())), to(qFloor(part.right()), qFloor(part.bottom()));
    const QRegion now = to.x() > from.x() && to.y() > from.y() ? QRegion(QRect(from, QSize(to.x() - from.x(), to.y() - from.y()))) : QRegion();
    if (now == m_part)
        return;
    m_part = now;
    m_window->update();
}

void Solid::tell() {
#ifndef Q_OS_MACOS
    // The table of this class is Qt's own business and may be another one in the next Qt: until the apps are built again, the
    // compositor is then told nothing, and makes a little more glass than it has to.
    static const bool KNOWN = QLibraryInfo::version().majorVersion() == QT_VERSION_MAJOR && QLibraryInfo::version().minorVersion() == QT_VERSION_MINOR;
    if (!KNOWN || !QGuiApplication::platformName().startsWith("wayland"))
        return;
    auto* native     = QGuiApplication::platformNativeInterface();
    auto* compositor = static_cast<wl_compositor*>(native->nativeResourceForIntegration("compositor"));
    auto* surface    = static_cast<wl_surface*>(native->nativeResourceForWindow("surface", m_window));
    if (!compositor || !surface || (surface == m_surface && m_part == m_told))
        return;
    auto* region = wl_compositor_create_region(compositor);
    for (const QRect& r : m_part)
        wl_region_add(region, r.x(), r.y(), r.width(), r.height());
    wl_surface_set_opaque_region(surface, region);             // it counts from the next picture on
    wl_region_destroy(region);
    m_surface = surface;
    m_told    = m_part;
#endif
}
