#include "WindowMenus.hpp"

#include "../desktop/view/WLSurface.hpp"
#include "../desktop/view/window/Window.hpp"
#include "../protocols/core/Compositor.hpp"
#include "appmenu.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

using namespace Dynos;

static PHLWINDOW windowOf(SP<CWLSurfaceResource> surface) {
    const auto OURS = surface ? Desktop::View::CWLSurface::fromResource(surface) : nullptr;
    const auto VIEW = OURS ? OURS->view() : nullptr;
    return VIEW ? Desktop::View::CWindow::fromView(VIEW) : nullptr;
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
        // Both end up in JSON, and D-Bus knows no other letters.
        const auto GOOD = [](std::string_view text) { return std::ranges::all_of(text, [](unsigned char c) { return std::isalnum(c) || std::string_view{"_./:-"}.contains(c); }); };
        if (!GOOD(service) || !GOOD(path))
            return;
        MENU->service = service;
        MENU->path    = path;
        if (const auto WINDOW = windowOf(MENU->surface.lock()); WINDOW)
            m_changed(WINDOW);
    });
}

const CAppMenus::SMenu* CAppMenus::of(PHLWINDOW window) const {
    for (const auto& menu : m_menus) {
        if (!menu->path.empty() && windowOf(menu->surface.lock()) == window)
            return menu.get();
    }
    return nullptr;
}
