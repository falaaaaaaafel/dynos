// The menus of apps. An app that has a menu bar can say where on D-Bus it is, and then leaves it out of its window. Two
// languages: org_kde_kwin_appmenu, which Firefox and everything made with Qt speak, and gtk_shell1, that of GTK and of
// LibreOffice. The desktop shows the menus in the island.
#pragma once

#include "../defines.hpp"
#include "../protocols/WaylandProtocol.hpp"

#include <functional>
#include <string>
#include <vector>

class COrgKdeKwinAppmenuManager;
class COrgKdeKwinAppmenu;
class CGtkShell1;
class CGtkSurface1;
class CWLSurfaceResource;

namespace Dynos {
    // Where the menus of one window are.
    struct SMenuPlace {
        std::string service, path;
        std::string window, app; // GTK only: where the things that they do are, those of the window and those of the app
    };

    class CAppMenus : public IWaylandProtocol {
      public:
        struct SMenu {
            SP<COrgKdeKwinAppmenu> resource;
            WP<CWLSurfaceResource> surface;
            SMenuPlace             place;
        };

        // `changed` is told whose menus are new.
        CAppMenus(std::function<void(PHLWINDOW)> changed);

        virtual void      bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
        // Null: it keeps its menus to itself.
        const SMenuPlace* of(PHLWINDOW window) const;

      private:
        void                                       create(COrgKdeKwinAppmenuManager* manager, uint32_t id, wl_resource* surface);

        std::vector<SP<COrgKdeKwinAppmenuManager>> m_managers;
        std::vector<UP<SMenu>>                     m_menus;
        std::function<void(PHLWINDOW)>             m_changed;
    };

    class CGtkMenus : public IWaylandProtocol {
      public:
        struct SMenu {
            SP<CGtkSurface1>       resource;
            WP<CWLSurfaceResource> surface;
            SMenuPlace             place;
        };

        CGtkMenus(std::function<void(PHLWINDOW)> changed);

        virtual void      bindManager(wl_client* client, void* data, uint32_t version, uint32_t id);
        const SMenuPlace* of(PHLWINDOW window) const;

      private:
        void                           create(CGtkShell1* shell, uint32_t id, wl_resource* surface);

        std::vector<SP<CGtkShell1>>    m_shells;
        std::vector<UP<SMenu>>         m_menus;
        std::function<void(PHLWINDOW)> m_changed;
    };
}
