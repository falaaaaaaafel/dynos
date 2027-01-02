// Mission Control shows pictures of the windows that move (shell/panels/Mission.qml), and nobody may see where the windows end and the
// pictures begin. Three things see to that, and each is done here, where one frame is one frame:
// - A picture for the shell is a portrait: the window as it is on the desktop, with its bar, its glass, its corners and its shadow, pixel
//   for pixel. Anybody else gets what the app draws, as before.
// - From the frame on in which the panel of the overview comes, the windows are not drawn, and the pictures lie where the windows were:
//   below the Dock and the island. Nobody has to be told, so no frame has both or neither.
// - When the panel goes, all of it, with the wallpaper, is one picture that dissolves over the real windows. Each pixel goes straight from
//   the one to the other: nothing is seen through anything, and no shadow is there twice.
#pragma once

#include "../desktop/DesktopTypes.hpp"
#include "../helpers/math/Math.hpp"
#include "../render/Framebuffer.hpp"

struct wl_client;

namespace Render {
    class CRenderContext;
}

namespace Dynos {
    // ---- the overview --------------------------------------------------------------------
    bool   isOverview(PHLLS layer);
    PHLLS  overviewOn(PHLMONITOR monitor); // its panel, for as long as it is there
    void   overviewEnds(PHLLS panel);      // it is about to go
    bool   overviewGoes(PHLMONITOR monitor);
    void   drawOverviewEnd(Render::CRenderContext& ctx, PHLMONITOR monitor);
    void   tickOverview();
    void   stopOverview();

    // ---- portraits -----------------------------------------------------------------------
    // While one of these lives, something is drawn as it is on the screen, but not for the screen: the glass in it is the one that is
    // kept (Panes.cpp), moved by `at`. A window is drawn where it rests, whatever its desktop does.
    class CPortrait {
      public:
        // `at`: the pixel of the screen that comes first. `behind`: what glass shows that is not there yet; nothing: it gets none.
        CPortrait(PHLMONITOR monitor, const Vector2D& at, SP<Render::IFramebuffer> behind);
        ~CPortrait();
        CPortrait(const CPortrait&)            = delete;
        CPortrait& operator=(const CPortrait&) = delete;

        static const CPortrait*    now();
        const Vector2D             m_at;
        const SP<Render::IFramebuffer> m_behind;

      private:
        PHLMONITORREF              m_monitor;
        Vector2D                   m_before;
        const CPortrait*           m_outer = nullptr;
    };

    bool                     sitsForPortraits(wl_client* client); // the shell
    Vector2D                 portraitSize(PHLWINDOW window);      // in pixels: the window and AIR on each side
    Vector2D                 portraitFrom(PHLWINDOW window);      // its first pixel on the screen
    void                     askPortrait(PHLWINDOW window);       // from the next frame: all of its glass has to be there, also what other windows cover
    bool                     portraitAsked(PHLWINDOW window);
    void                     portraitsTaken(PHLMONITOR monitor);
    SP<Render::IFramebuffer> sceneBehind(PHLMONITOR monitor);     // the desktop without windows; kept until `portraitsTaken`
}
