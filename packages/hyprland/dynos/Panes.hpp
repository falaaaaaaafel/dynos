// Panes of liquid glass that are drawn once and then only copied. Hyprland blurs what is behind a surface anew whenever something of it
// is drawn, even if only a word on it changed. Here each pane keeps its finished picture, in two parts: the level middle at a quarter
// of the width and height, for nothing in it is finer than that, and the edge pixel for pixel. A part of it is worked out again
// when something behind that part has changed, and for that every damage to the screen is remembered together with the surface that caused it.
// (That the blur can be kept until something behind it changes is an idea of hyprglass.)
#pragma once

#include "Glass.hpp"
#include "Morphing.hpp"

#include <vector>

class IPassElement;

namespace Render {
    class IFramebuffer;
}

namespace Dynos {
    // ---- who changed what ----------------------------------------------------------------
    // While one of these lives, what is damaged on the screens is the doing of this surface: what is behind it did not change.
    class CCause {
      public:
        struct SPointer {}; // drawn by us, over everything
        explicit CCause(const SP<CWLSurfaceResource>& surface);
        explicit CCause(const SP<Render::ITexture>& picture); // of a surface that is gone and fades away
        explicit CCause(SPointer);
        ~CCause();
        CCause(const CCause&)            = delete;
        CCause& operator=(const CCause&) = delete;

      private:
        const void* m_before = nullptr;
    };
    void damaged(const void* screen, const CRegion& region); // from the damage ring of a screen, which is its name here
    void frameBegins(const void* screen);                    // what is damaged from now on belongs to the next one

    // ---- the panes -----------------------------------------------------------------------
    struct SPane;
    struct SGlassScreen; // the panes of one screen and what they share
    SP<SGlassScreen> makeGlassScreen();

    // What is to be done for a pane in this frame. All of it in pixels of the screen.
    struct SPanePlan {
        SP<SPane> pane;
        CRegion   fresh; // has to be worked out anew
        CRegion   needs; // what of the screen that takes: it has to be there when the pane is drawn, whatever lies on top of it
        CRegion   solid; // nothing behind it is seen through the pane other than by its picture
        CRegion   hidden; // the surface that lies on it covers it there
        float     there = 1; // less: a panel that fades (SPanel)
        Vector2D  shift;     // from what is being drawn to the screen, which the pane is laid out for: a portrait begins at another pixel (Overview.hpp)
        SP<Render::IFramebuffer> from; // what is behind the pane, where it is not what has been drawn so far
        SP<SPanePlan> cards; // the same pane, but softer: what is seen of it below the cards of the surface
        SP<SPanePlan> next; // another pane of the same surface; `needs` and `solid` of the first are those of all
    };

    // Goes through a frame from the bottom to the top before it is drawn, and gives each surface with glass its plan. What gets none is drawn
    // in the old way (Acrylic.cpp): turned windows, screens with other colours than the usual ones, pictures that are not for a screen.
    struct SFrameGlass {
        CRegion fresh, needs; // of all panes together
    };
    SFrameGlass planGlass(Render::CRenderContext& ctx, const std::vector<IPassElement*>& elements);
    bool        glassKept(PHLWINDOW window); // all of the glass of this window has been drawn: a portrait needs nothing else

    void        refreshGlass(Render::CRenderContext& ctx, const SP<SPanePlan>& plan);
    void        paintGlass(Render::CRenderContext& ctx, const SP<SPanePlan>& plan, float alpha, const CRegion& where);
    // The softer pane, where something that lets light through lies on it: a card, a button, a row that is chosen. The surface itself tells where
    // that is, so no app has to say it. `laid`: where its picture `surface` is on the screen; the place in there is that of the context.
    void        paintCards(Render::CRenderContext& ctx, const SP<SPanePlan>& plan, const SP<Render::ITexture>& surface, const CBox& laid, float alpha, const CRegion& where);
    // The pane of a window whose app lies on it as a sheet (Room.hpp). False: there is none that could be kept.
    bool        layGlass(Render::CRenderContext& ctx, const SP<SPanePlan>& plan, const CBox& window, float alpha);

    // The pane of a menu that opens or closes. Without a plan it is a plain one, as high contrast has it.
    void        paintMorph(Render::CRenderContext& ctx, const SMorphed& morph, const SP<SPanePlan>& plan, float alpha, const CRegion& damage);
}
