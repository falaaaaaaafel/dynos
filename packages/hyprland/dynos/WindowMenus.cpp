#include "WindowMenus.hpp"

#include "../desktop/view/WLSurface.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../protocols/core/Compositor.hpp"
#include "appmenu.hpp"
#include "gtk-shell.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

using namespace Dynos;

static PHLWINDOW windowOf(SP<CWLSurfaceResource> surface) {
    const auto OURS = surface ? Desktop::View::CWLSurface::fromResource(surface) : nullptr;
    const auto VIEW = OURS ? OURS->view() : nullptr;
    return VIEW ? Desktop::View::CWindow::fromView(VIEW) : nullptr;
}

// All of it ends up in JSON, and D-Bus knows no other letters.
static bool good(std::string_view text) {
    return std::ranges::all_of(text, [](unsigned char c) { return std::isalnum(c) || std::string_view{"_./:-"}.contains(c); });
}

template <typename T>
static const SMenuPlace* placeOf(const std::vector<UP<T>>& menus, PHLWINDOW window) {
    for (const auto& menu : menus) {
        if (!menu->place.path.empty() && windowOf(menu->surface.lock()) == window)
            return &menu->place;
    }
    return nullptr;
}

CAppMenus::CAppMenus(std::function<void(PHLWINDOW)> changed) : IWaylandProtocol(&org_kde_kwin_appmenu_manager_interface, 2, "AppMenus"), m_changed(std::move(changed)) {}

void CAppMenus::bindManager(wl_client* client, void* data, uint32_t version, uint32_t id) {
    const auto MANAGER = m_managers.emplace_back(makeShared<COrgKdeKwinAppmenuManager>(client, version, id));
    if (!MANAGER->resource()) {
        wl_client_post_no_memory(client);
        m_managers.pop_back();
        return;
    }
    const auto GONE = [this](COrgKdeKwinAppmenuManager* one) { std::erase_if(m_managers, [one](const auto& other) { return other.get() == one; }); };
    MANAGER->setRelease(GONE);
    MANAGER->setOnDestroy(GONE);
    MANAGER->setCreate([this](COrgKdeKwinAppmenuManager* manager, uint32_t id, wl_resource* surface) { create(manager, id, surface); });
}

void CAppMenus::create(COrgKdeKwinAppmenuManager* manager, uint32_t id, wl_resource* surface) {
    auto       resource = makeShared<COrgKdeKwinAppmenu>(manager->client(), manager->version(), id);
    if (!resource->resource()) {
        manager->noMemory();
        return;
    }
    const auto MENU = m_menus.emplace_back(makeUnique<SMenu>(SMenu{.resource = resource, .surface = CWLSurfaceResource::fromResource(surface)})).get();
    const auto GONE = [this](COrgKdeKwinAppmenu* one) {
        PHLWINDOW window;
        for (const auto& menu : m_menus) {
            if (menu->resource.get() == one)
                window = windowOf(menu->surface.lock());
        }
        std::erase_if(m_menus, [one](const auto& other) { return other->resource.get() == one; });
        if (window)
            m_changed(window);
    };
    resource->setRelease(GONE);
    resource->setOnDestroy(GONE);
    resource->setSetAddress([this, MENU](COrgKdeKwinAppmenu*, const char* service, const char* path) {
        if (!good(service) || !good(path))
            return;
        MENU->place = {.service = service, .path = path};
        if (const auto WINDOW = windowOf(MENU->surface.lock()); WINDOW)
            m_changed(WINDOW);
    });
}

const SMenuPlace* CAppMenus::of(PHLWINDOW window) const {
    return placeOf(m_menus, window);
}

CGtkMenus::CGtkMenus(std::function<void(PHLWINDOW)> changed) : IWaylandProtocol(&gtk_shell1_interface, 1, "GtkMenus"), m_changed(std::move(changed)) {}

void CGtkMenus::bindManager(wl_client* client, void* data, uint32_t version, uint32_t id) {
    const auto SHELL = m_shells.emplace_back(makeShared<CGtkShell1>(client, version, id));
    if (!SHELL->resource()) {
        wl_client_post_no_memory(client);
        m_shells.pop_back();
        return;
    }
    SHELL->setOnDestroy([this](CGtkShell1* one) { std::erase_if(m_shells, [one](const auto& other) { return other.get() == one; }); });
    SHELL->setGetGtkSurface([this](CGtkShell1* shell, uint32_t id, wl_resource* surface) { create(shell, id, surface); });
    SHELL->sendCapabilities(GTK_SHELL1_CAPABILITY_GLOBAL_MENU_BAR); // so the bar does not have to be in the window
}

void CGtkMenus::create(CGtkShell1* shell, uint32_t id, wl_resource* surface) {
    auto resource = makeShared<CGtkSurface1>(shell->client(), shell->version(), id);
    if (!resource->resource()) {
        shell->noMemory();
        return;
    }
    const auto MENU = m_menus.emplace_back(makeUnique<SMenu>(SMenu{.resource = resource, .surface = CWLSurfaceResource::fromResource(surface)})).get();
    resource->setOnDestroy([this](CGtkSurface1* one) { std::erase_if(m_menus, [one](const auto& other) { return other->resource.get() == one; }); });
    resource->setSetDbusProperties([this, MENU](CGtkSurface1*, const char*, const char*, const char* path, const char* window, const char* app, const char* service) {
        const auto TEXT  = [](const char* text) { return std::string{text ? text : ""}; };
        SMenuPlace place = {.service = TEXT(service), .path = TEXT(path), .window = TEXT(window), .app = TEXT(app)};
        if (!good(place.service) || !good(place.path) || !good(place.window) || !good(place.app))
            return;
        MENU->place = std::move(place);
        if (const auto WINDOW = windowOf(MENU->surface.lock()); WINDOW)
            m_changed(WINDOW);
    });
}

const SMenuPlace* CGtkMenus::of(PHLWINDOW window) const {
    return placeOf(m_menus, window);
}
