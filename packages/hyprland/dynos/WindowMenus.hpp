// The menus of apps. An app that has a menu bar can say where on D-Bus it is (org_kde_kwin_appmenu, which Firefox and
// everything made with Qt speak) and then leaves it out of its window. The desktop shows it in the island.
#pragma once

#include "../defines.hpp"
#include "../protocols/WaylandProtocol.hpp"

#include <functional>
#include <string>
#include <vector>

class COrgKdeKwinAppmenuManager;
class COrgKdeKwinAppmenu;
class CWLSurfaceResource;

namespace Dynos {
    class CAppMenus : public IWaylandProtocol {
      public:
        struct SMenu {
            SP<COrgKdeKwinAppmenu> resource;
            WP<CWLSurfaceResource> surface;
            std::string            service, path;
        };

        // `changed` is told whose menus are new.
        CAppMenus(std::function<void(PHLWINDOW)> changed);

        virtual void  bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
        // Null: it keeps its menus to itself.
        const SMenu*  of(PHLWINDOW window) const;

      private:
        void                                       create(COrgKdeKwinAppmenuManager* manager, uint32_t id, wl_resource* surface);

        std::vector<SP<COrgKdeKwinAppmenuManager>> m_managers;
        std::vector<UP<SMenu>>                     m_menus;
        std::function<void(PHLWINDOW)>             m_changed;
    };
}
